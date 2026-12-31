// UTF-8编码
#include <g3dxml/XMLValidator.h>
#include <geo3dml/Utils.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <libxml/uri.h>
#include <libxml/xinclude.h>
#include <libxml/xmlschemas.h>
#include <libxml/xmlerror.h>
#include "SchemaData.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>

using namespace g3dxml;

namespace {

	namespace fs = std::filesystem;

	const char* NS_1_0 = "http://www.cgs.gov.cn/geo3dml";
	const char* NS_2_0 = "http://www.iheg.cgs.gov.cn/Standard/geo3dml";
	const char* NS_2_X = "http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x";
	const char* NS_XINCLUDE = "http://www.w3.org/2001/XInclude";

	std::string NormalizeNamespace(const std::string& uri) {
		if (uri.compare(0, 8, "https://") == 0) {
			return "http://" + uri.substr(8);
		}
		return uri;
	}

	bool IsHttpsVariant(const std::string& uri) {
		return uri.compare(0, 8, "https://") == 0 && SchemaVersionFromNamespace(uri) != Schema_Unknown;
	}

	bool LooksLikeGeo3DML(const std::string& uri) {
		return uri.find("geo3dml") != std::string::npos;
	}

	std::string NodeNamespace(xmlNodePtr node) {
		if (node != nullptr && node->ns != nullptr && node->ns->href != nullptr) {
			return reinterpret_cast<const char*>(node->ns->href);
		}
		return std::string();
	}

	std::string TrimMessage(const char* message) {
		if (message == nullptr) {
			return std::string();
		}
		std::string s(message);
		while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) {
			s.pop_back();
		}
		return s;
	}

	std::string ElementPath(xmlNodePtr node) {
		std::vector<std::string> parts;
		for (xmlNodePtr n = node; n != nullptr && n->type == XML_ELEMENT_NODE; n = n->parent) {
			int index = 1;
			for (xmlNodePtr s = n->prev; s != nullptr; s = s->prev) {
				if (s->type == XML_ELEMENT_NODE && xmlStrEqual(s->name, n->name)) {
					++index;
				}
			}
			parts.push_back(std::string(reinterpret_cast<const char*>(n->name)) + "[" + std::to_string(index) + "]");
		}
		std::string path;
		for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
			if (!path.empty()) {
				path += "/";
			}
			path += *it;
		}
		return path;
	}

	int SubtreeMaxLine(xmlNodePtr node) {
		int maxLine = node->line;
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			if (cur->type == XML_ELEMENT_NODE) {
				maxLine = std::max(maxLine, SubtreeMaxLine(cur));
			}
		}
		return maxLine;
	}

	/// libxml2的XInclude要求href为合法URI。将href中的非ASCII字符（如中文文件名）等
	/// 百分号编码，保留URI保留字符与已有的百分号编码，重复编码结果不变。
	void EscapeIncludeHrefs(xmlNodePtr node) {
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			if (cur->type != XML_ELEMENT_NODE) {
				continue;
			}
			if (NodeNamespace(cur) == NS_XINCLUDE && xmlStrEqual(cur->name, BAD_CAST "include")) {
				xmlChar* href = xmlGetProp(cur, BAD_CAST "href");
				if (href != nullptr) {
					xmlChar* escaped = xmlURIEscapeStr(href, BAD_CAST "%:/?#[]@!$&'()*+,;=");
					if (escaped != nullptr) {
						xmlSetProp(cur, BAD_CAST "href", escaped);
						xmlFree(escaped);
					}
					xmlFree(href);
				}
				continue;
			}
			EscapeIncludeHrefs(cur);
		}
	}

	/// 展开前记录xi:include元素指针对应的目标文件（展开后原节点变为XML_XINCLUDE_START标记，href属性可能被移除）。
	void CollectIncludeTargets(xmlNodePtr node, const std::string& base, std::map<xmlNodePtr, std::string>& targets) {
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			if (cur->type != XML_ELEMENT_NODE) {
				continue;
			}
			if (NodeNamespace(cur) == NS_XINCLUDE && xmlStrEqual(cur->name, BAD_CAST "include")) {
				xmlChar* href = xmlGetProp(cur, BAD_CAST "href");
				if (href != nullptr) {
					std::string resolved(reinterpret_cast<const char*>(href));
					xmlChar* uri = xmlBuildURI(href, BAD_CAST base.c_str());
					if (uri != nullptr) {
						resolved = reinterpret_cast<const char*>(uri);
						xmlFree(uri);
					}
					targets[cur] = resolved;
					xmlFree(href);
				}
				continue;
			}
			CollectIncludeTargets(cur, base, targets);
		}
	}

	/// XInclude展开后，内容位于XML_XINCLUDE_START/END标记之间；据此建立节点到源文件的映射。
	void BuildSourceMap(xmlNodePtr node, std::vector<std::string>& stack,
		std::map<xmlNodePtr, std::string>& sourceMap, const std::string& mainFile,
		const std::map<xmlNodePtr, std::string>& includeTargets) {
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			if (cur->type == XML_XINCLUDE_START) {
				std::string base = stack.empty() ? mainFile : stack.back();
				std::string resolved = base;
				auto it = includeTargets.find(cur);
				if (it != includeTargets.end()) {
					resolved = it->second;
				} else {
					xmlChar* href = xmlGetProp(cur, BAD_CAST "href");
					if (href != nullptr) {
						xmlChar* uri = xmlBuildURI(href, BAD_CAST base.c_str());
						if (uri != nullptr) {
							resolved = reinterpret_cast<const char*>(uri);
							xmlFree(uri);
						} else {
							resolved = reinterpret_cast<const char*>(href);
						}
						xmlFree(href);
					}
				}
				stack.push_back(resolved);
				continue;
			}
			if (cur->type == XML_XINCLUDE_END) {
				if (!stack.empty()) {
					stack.pop_back();
				}
				continue;
			}
			if (cur->type == XML_ELEMENT_NODE) {
				if (!stack.empty()) {
					sourceMap[cur] = stack.back();
				}
				BuildSourceMap(cur, stack, sourceMap, mainFile, includeTargets);
			}
		}
	}

	std::string SourceFile(xmlNodePtr node, const std::map<xmlNodePtr, std::string>* sourceMap, const std::string& mainFile) {
		if (sourceMap != nullptr) {
			for (xmlNodePtr n = node; n != nullptr; n = n->parent) {
				auto it = sourceMap->find(n);
				if (it != sourceMap->end()) {
					return it->second;
				}
			}
		}
		return mainFile;
	}

	std::once_flag g_initOnce;
	std::once_flag g_extractOnce;
	fs::path g_schemaDir;

	void InitLibXml2() {
		xmlInitParser();
	}

	void ExtractSchemas() {
		fs::path dir = fs::temp_directory_path() / "geo3dml-schemas" / schemadata::bundleHash;
		for (int i = 0; i < schemadata::fileCount; ++i) {
			const schemadata::EmbeddedFile& f = schemadata::files[i];
			fs::path target = dir / f.path;
			if (fs::exists(target)) {
				continue;
			}
			fs::create_directories(target.parent_path());
			std::ofstream out(target, std::ios::binary | std::ios::trunc);
			out.write(reinterpret_cast<const char*>(f.data), static_cast<std::streamsize>(f.size));
		}
		g_schemaDir = dir;
	}

	/// 进程 lifetime 缓存，故意不释放（避免与libxml2全局清理的顺序问题）。
	std::mutex& SchemaMutex() {
		static std::mutex m;
		return m;
	}
	std::map<int, xmlSchemaPtr>& SchemaMap() {
		static std::map<int, xmlSchemaPtr> m;
		return m;
	}

	void SchemaParseErrorCb(void* ctx, const xmlError* err) {
		std::string* out = static_cast<std::string*>(ctx);
		if (err != nullptr && err->message != nullptr) {
			if (!out->empty()) {
				*out += "; ";
			}
			if (err->file != nullptr) {
				*out += std::string(err->file) + ":" + std::to_string(err->line) + ": ";
			}
			*out += TrimMessage(err->message);
		}
	}

	xmlSchemaPtr AcquireSchema(SchemaVersion version, std::string& error) {
		const char* entry = nullptr;
		switch (version) {
		case Schema_1_0:
			entry = "geo3dml/1.0/Geo3DML.xsd";
			break;
		case Schema_2_0:
			entry = "geo3dml/2.0/Geo3DML.xsd";
			break;
		case Schema_2_x:
			entry = "geo3dml/2.x/Geo3DML.xsd";
			break;
		default:
			error = "no schema available for unknown version";
			return nullptr;
		}
		std::call_once(g_extractOnce, ExtractSchemas);
		std::lock_guard<std::mutex> lock(SchemaMutex());
		auto it = SchemaMap().find(static_cast<int>(version));
		if (it != SchemaMap().end()) {
			return it->second;
		}
		fs::path entryPath = g_schemaDir / entry;
		xmlSchemaParserCtxtPtr ctxt = xmlSchemaNewParserCtxt(entryPath.string().c_str());
		if (ctxt == nullptr) {
			error = "failed to create schema parser context";
			return nullptr;
		}
		xmlSchemaSetParserStructuredErrors(ctxt, SchemaParseErrorCb, &error);
		xmlSchemaPtr schema = xmlSchemaParse(ctxt);
		xmlSchemaFreeParserCtxt(ctxt);
		if (schema == nullptr) {
			if (error.empty()) {
				error = "failed to compile schema " + std::string(entry);
			}
			return nullptr;
		}
		SchemaMap().emplace(static_cast<int>(version), schema);
		return schema;
	}

	struct Segment {
		xmlNodePtr root = nullptr;
		SchemaVersion version = Schema_Unknown;
		int startLine = 0;
		int endLine = 0;
	};

	struct ErrorCollectContext {
		std::vector<ValidationIssue>* issues = nullptr;
		std::string mainFile;
		const std::vector<Segment>* segments = nullptr;
		const std::map<xmlNodePtr, std::string>* sourceMap = nullptr;
		bool filterSegments = false;
		std::string code;
	};

	bool InsideSegment(xmlNodePtr node, const std::vector<Segment>& segments) {
		for (xmlNodePtr n = node; n != nullptr; n = n->parent) {
			for (const Segment& s : segments) {
				if (n == s.root) {
					return true;
				}
			}
		}
		return false;
	}

	void CollectErrorCb(void* ctx, const xmlError* err) {
		ErrorCollectContext* c = static_cast<ErrorCollectContext*>(ctx);
		if (err == nullptr || c == nullptr) {
			return;
		}
		xmlNodePtr node = static_cast<xmlNodePtr>(err->node);
		if (c->filterSegments && c->segments != nullptr) {
			if (node != nullptr) {
				if (InsideSegment(node, *c->segments)) {
					return;
				}
			} else if (err->line > 0) {
				for (const Segment& s : *c->segments) {
					if (err->line >= s.startLine && err->line <= s.endLine) {
						return;
					}
				}
			}
		}
		ValidationIssue issue;
		issue.severity = (err->level == XML_ERR_WARNING) ? IssueSeverity::Warning : IssueSeverity::Error;
		issue.code = c->code;
		issue.file = (node != nullptr) ? SourceFile(node, c->sourceMap, c->mainFile) : c->mainFile;
		issue.line = err->line;
		issue.column = err->int2;
		if (node != nullptr) {
			issue.elementPath = ElementPath(node);
		}
		issue.message = TrimMessage(err->message);
		issue.rawMessage = issue.message;
		c->issues->push_back(std::move(issue));
	}

	void RunSchemaValidation(xmlSchemaPtr schema, xmlDocPtr doc, ErrorCollectContext& ctx) {
		xmlSchemaValidCtxtPtr vctxt = xmlSchemaNewValidCtxt(schema);
		if (vctxt == nullptr) {
			ValidationIssue issue;
			issue.code = "SCHEMA";
			issue.file = ctx.mainFile;
			issue.message = "failed to create schema validation context";
			ctx.issues->push_back(std::move(issue));
			return;
		}
		xmlSchemaSetValidStructuredErrors(vctxt, CollectErrorCb, &ctx);
		xmlSchemaValidateDoc(vctxt, doc);
		xmlSchemaFreeValidCtxt(vctxt);
	}

	void NormalizeNamespaceDecl(xmlNsPtr ns, std::set<std::string>& variants) {
		if (ns == nullptr || ns->href == nullptr) {
			return;
		}
		std::string href(reinterpret_cast<const char*>(ns->href));
		if (!IsHttpsVariant(href)) {
			return;
		}
		variants.insert(href);
		std::string canonical = NormalizeNamespace(href);
		xmlChar* old = const_cast<xmlChar*>(ns->href);
		ns->href = xmlStrdup(BAD_CAST canonical.c_str());
		xmlFree(old);
	}

	void NormalizeHttpsNamespaces(xmlNodePtr node, std::set<std::string>& variants) {
		if (node->type == XML_ELEMENT_NODE) {
			NormalizeNamespaceDecl(node->ns, variants);
			for (xmlAttrPtr a = node->properties; a != nullptr; a = a->next) {
				NormalizeNamespaceDecl(a->ns, variants);
			}
			for (xmlNsPtr ns = node->nsDef; ns != nullptr; ns = ns->next) {
				NormalizeNamespaceDecl(ns, variants);
			}
		}
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			NormalizeHttpsNamespaces(cur, variants);
		}
	}

	void ScanSegments(xmlNodePtr node, SchemaVersion rootVersion, std::vector<Segment>& segments,
		std::set<std::string>& unknownNamespaces, bool& hasForeignKnown) {
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			if (cur->type != XML_ELEMENT_NODE) {
				continue;
			}
			std::string ns = NodeNamespace(cur);
			std::string parentNs = NodeNamespace(node);
			SchemaVersion v = SchemaVersionFromNamespace(ns);
			bool boundary = NormalizeNamespace(ns) != NormalizeNamespace(parentNs);
			if (v != Schema_Unknown && v != rootVersion && boundary) {
				Segment s;
				s.root = cur;
				s.version = v;
				s.startLine = cur->line;
				s.endLine = SubtreeMaxLine(cur);
				segments.push_back(s);
				hasForeignKnown = true;
				continue;
			}
			if (v == Schema_Unknown && LooksLikeGeo3DML(ns) && boundary) {
				unknownNamespaces.insert(ns);
				Segment s;
				s.root = cur;
				s.version = Schema_Unknown;
				s.startLine = cur->line;
				s.endLine = SubtreeMaxLine(cur);
				segments.push_back(s);
				continue;
			}
			ScanSegments(cur, rootVersion, segments, unknownNamespaces, hasForeignKnown);
		}
	}

	void ScanStrictViolations(xmlNodePtr node, SchemaVersion rootVersion,
		std::set<std::string>& foreignVersions, std::set<std::string>& httpsVariants, std::set<std::string>& unknownNamespaces) {
		if (node->type == XML_ELEMENT_NODE) {
			std::string ns = NodeNamespace(node);
			SchemaVersion v = SchemaVersionFromNamespace(ns);
			if (v != Schema_Unknown && v != rootVersion) {
				foreignVersions.insert(SchemaVersionToString(v));
			}
			if (IsHttpsVariant(ns)) {
				httpsVariants.insert(ns);
			}
			if (v == Schema_Unknown && LooksLikeGeo3DML(ns)) {
				unknownNamespaces.insert(ns);
			}
		}
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			ScanStrictViolations(cur, rootVersion, foreignVersions, httpsVariants, unknownNamespaces);
		}
	}

	void ScanResidualIncludes(xmlNodePtr node, const std::string& file, std::vector<ValidationIssue>& issues) {
		for (xmlNodePtr cur = node->children; cur != nullptr; cur = cur->next) {
			if (cur->type != XML_ELEMENT_NODE) {
				continue;
			}
			if (NodeNamespace(cur) == NS_XINCLUDE && xmlStrEqual(cur->name, BAD_CAST "include")) {
				ValidationIssue issue;
				issue.code = "INCLUDE";
				issue.file = file;
				issue.line = cur->line;
				issue.elementPath = ElementPath(cur);
				issue.message = "XInclude resolution failed; the referenced document may be missing or unreadable";
				issue.suggestion = "check the href target and its path relative to the project directory";
				issues.push_back(std::move(issue));
			} else {
				ScanResidualIncludes(cur, file, issues);
			}
		}
	}

	void XIncludeErrorCb(void* ctx, const xmlError* err) {
		ErrorCollectContext* c = static_cast<ErrorCollectContext*>(ctx);
		if (err == nullptr || c == nullptr || err->domain != XML_FROM_XINCLUDE) {
			return;
		}
		ValidationIssue issue;
		issue.severity = IssueSeverity::Error;
		issue.code = "INCLUDE";
		issue.file = c->mainFile;
		issue.line = err->line;
		issue.message = TrimMessage(err->message);
		issue.rawMessage = issue.message;
		issue.suggestion = "check the href target and its path relative to the project directory";
		c->issues->push_back(std::move(issue));
	}

	ValidationIssue MakeIssue(IssueSeverity severity, const std::string& code, const std::string& file,
		const std::string& message, const std::string& suggestion = "") {
		ValidationIssue issue;
		issue.severity = severity;
		issue.code = code;
		issue.file = file;
		issue.message = message;
		issue.suggestion = suggestion;
		return issue;
	}

	struct DocGuard {
		xmlDocPtr doc = nullptr;
		~DocGuard() {
			if (doc != nullptr) {
				xmlFreeDoc(doc);
			}
		}
	};

}

namespace g3dxml {

	SchemaVersion SchemaVersionFromNamespace(const std::string& uri) {
		std::string n = NormalizeNamespace(uri);
		if (n == NS_2_X) {
			return Schema_2_x;
		}
		if (n == NS_2_0) {
			return Schema_2_0;
		}
		if (n == NS_1_0) {
			return Schema_1_0;
		}
		return Schema_Unknown;
	}

	bool IsGeo3DMLNamespace(const std::string& uri) {
		return SchemaVersionFromNamespace(uri) != Schema_Unknown;
	}

	XMLValidator::XMLValidator() {
	}

	XMLValidator::~XMLValidator() {
	}

	bool XMLValidator::Validate(const std::string& file, const ValidationOptions& options) {
		issues_.clear();
		fatal_.clear();
		rootVersion_ = Schema_Unknown;
		rootNamespace_.clear();
		rootElement_.clear();
		std::call_once(g_initOnce, InitLibXml2);

		xmlParserCtxtPtr ctxt = xmlNewParserCtxt();
		if (ctxt == nullptr) {
			fatal_ = "failed to create XML parser context for " + file;
			issues_.push_back(MakeIssue(IssueSeverity::Error, "PARSE", file, fatal_));
			return false;
		}
		ErrorCollectContext parseCtx;
		parseCtx.issues = &issues_;
		parseCtx.mainFile = file;
		parseCtx.code = "PARSE";
		xmlCtxtSetErrorHandler(ctxt, CollectErrorCb, &parseCtx);
		DocGuard guard;
		guard.doc = xmlCtxtReadFile(ctxt, file.c_str(), nullptr, XML_PARSE_NONET | XML_PARSE_HUGE);
		bool wellFormed = (ctxt->wellFormed != 0);
		xmlFreeParserCtxt(ctxt);
		if (!wellFormed || guard.doc == nullptr || xmlDocGetRootElement(guard.doc) == nullptr) {
			if (issues_.empty()) {
				issues_.push_back(MakeIssue(IssueSeverity::Error, "PARSE", file, "file is not well-formed XML"));
			}
			fatal_ = issues_.back().message;
			return false;
		}
		xmlDocPtr doc = guard.doc;
		if (doc->encoding != nullptr && !geo3dml::IsiEqual(reinterpret_cast<const char*>(doc->encoding), "utf-8")
			&& !geo3dml::IsiEqual(reinterpret_cast<const char*>(doc->encoding), "utf8")) {
			std::string enc(reinterpret_cast<const char*>(doc->encoding));
			issues_.push_back(MakeIssue(IssueSeverity::Error, "ENCODING", file,
				"file encoding is " + enc + "; Geo3DML XML requires UTF-8",
				"convert the file to UTF-8"));
			fatal_ = issues_.back().message;
			return false;
		}

		xmlNodePtr root = xmlDocGetRootElement(doc);
		EscapeIncludeHrefs(root);
		std::map<xmlNodePtr, std::string> includeTargets;
		CollectIncludeTargets(root, file, includeTargets);
		ErrorCollectContext xiCtx;
		xiCtx.issues = &issues_;
		xiCtx.mainFile = file;
		xiCtx.code = "INCLUDE";
		xmlSetStructuredErrorFunc(&xiCtx, XIncludeErrorCb);
		xmlXIncludeProcessFlags(doc, XML_PARSE_NONET | XML_PARSE_HUGE);
		xmlSetStructuredErrorFunc(nullptr, nullptr);
		ScanResidualIncludes(root, file, issues_);
		std::map<xmlNodePtr, std::string> sourceMap;
		{
			std::vector<std::string> stack;
			BuildSourceMap(root, stack, sourceMap, file, includeTargets);
		}

		rootElement_ = reinterpret_cast<const char*>(root->name);
		rootNamespace_ = NodeNamespace(root);
		rootVersion_ = SchemaVersionFromNamespace(rootNamespace_);
		if (rootElement_ != "Geo3DProject" && rootElement_ != "Geo3DModel" && rootElement_ != "Geo3DMap") {
			issues_.push_back(MakeIssue(IssueSeverity::Error, "ROOT", file,
				"root element <" + rootElement_ + "> is not a Geo3DML document root (Geo3DProject/Geo3DModel/Geo3DMap)"));
			return IsOK();
		}
		if (rootVersion_ == Schema_Unknown) {
			if (LooksLikeGeo3DML(rootNamespace_)) {
				IssueSeverity sev = options.strict ? IssueSeverity::Error : IssueSeverity::Warning;
				issues_.push_back(MakeIssue(sev, "NS_UNKNOWN", file,
					"unknown Geo3DML namespace <" + rootNamespace_ + ">; schema validation skipped",
					"use one of the standard namespace URIs"));
			} else {
				issues_.push_back(MakeIssue(IssueSeverity::Error, "ROOT", file,
					"root element is not in a Geo3DML namespace <" + rootNamespace_ + ">"));
			}
			return IsOK();
		}

		std::string schemaError;
		xmlSchemaPtr schema = nullptr;
		if (options.schema) {
			schema = AcquireSchema(rootVersion_, schemaError);
			if (schema == nullptr) {
				issues_.push_back(MakeIssue(IssueSeverity::Warning, "SCHEMA_MISSING", file,
					"schema for version " + SchemaVersionToString(rootVersion_) + " is unavailable: " + schemaError
					+ "; schema validation skipped"));
				return IsOK();
			}
		}

		if (options.strict) {
			std::set<std::string> foreignVersions, httpsVariants, unknownNamespaces;
			ScanStrictViolations(root, rootVersion_, foreignVersions, httpsVariants, unknownNamespaces);
			if (!foreignVersions.empty()) {
				std::string list;
				for (const std::string& v : foreignVersions) {
					if (!list.empty()) {
						list += ", ";
					}
					list += v;
				}
				issues_.push_back(MakeIssue(IssueSeverity::Error, "NS_MIX", file,
					"document mixes Geo3DML versions: root " + SchemaVersionToString(rootVersion_) + ", foreign " + list,
					"use a single version namespace throughout the document"));
			}
			for (const std::string& uri : httpsVariants) {
				issues_.push_back(MakeIssue(IssueSeverity::Error, "NS_VARIANT", file,
					"namespace <" + uri + "> uses https; the standard specifies <" + NormalizeNamespace(uri) + ">",
					"replace https with http in the namespace URI"));
			}
			for (const std::string& uri : unknownNamespaces) {
				issues_.push_back(MakeIssue(IssueSeverity::Error, "NS_UNKNOWN", file,
					"unknown Geo3DML namespace <" + uri + ">",
					"use one of the standard namespace URIs"));
			}
			if (options.schema) {
				ErrorCollectContext ctx;
				ctx.issues = &issues_;
				ctx.mainFile = file;
				ctx.sourceMap = &sourceMap;
				ctx.code = "SCHEMA";
				RunSchemaValidation(schema, doc, ctx);
			}
			return IsOK();
		}

		std::set<std::string> httpsVariants;
		NormalizeHttpsNamespaces(root, httpsVariants);
		for (const std::string& uri : httpsVariants) {
			issues_.push_back(MakeIssue(IssueSeverity::Warning, "NS_VARIANT", file,
				"namespace <" + uri + "> uses https; the standard specifies <" + NormalizeNamespace(uri) + ">",
				"replace https with http in the namespace URI"));
		}
		std::vector<Segment> segments;
		std::set<std::string> unknownNamespaces;
		bool hasForeignKnown = false;
		ScanSegments(root, rootVersion_, segments, unknownNamespaces, hasForeignKnown);
		if (hasForeignKnown) {
			std::set<std::string> versions;
			for (const Segment& s : segments) {
				if (s.version != Schema_Unknown) {
					versions.insert(SchemaVersionToString(s.version));
				}
			}
			std::string list;
			for (const std::string& v : versions) {
				if (!list.empty()) {
					list += ", ";
				}
				list += v;
			}
			issues_.push_back(MakeIssue(IssueSeverity::Warning, "NS_MIX", file,
				"document mixes Geo3DML versions: root " + SchemaVersionToString(rootVersion_) + ", foreign " + list
				+ "; consumers requiring a single version may fail to read",
				"use a single version namespace throughout the document"));
		}
		for (const std::string& uri : unknownNamespaces) {
			issues_.push_back(MakeIssue(IssueSeverity::Warning, "NS_UNKNOWN", file,
				"unknown Geo3DML namespace <" + uri + ">; subtree not schema-validated",
				"use one of the standard namespace URIs"));
		}

		if (options.schema) {
			ErrorCollectContext ctx;
			ctx.issues = &issues_;
			ctx.mainFile = file;
			ctx.segments = &segments;
			ctx.sourceMap = &sourceMap;
			ctx.filterSegments = true;
			ctx.code = "SCHEMA";
			RunSchemaValidation(schema, doc, ctx);

			for (const Segment& s : segments) {
				if (s.version == Schema_Unknown) {
					continue;
				}
				std::string segSchemaError;
				xmlSchemaPtr segSchema = AcquireSchema(s.version, segSchemaError);
				if (segSchema == nullptr) {
					ValidationIssue issue = MakeIssue(IssueSeverity::Warning, "SCHEMA_MISSING", SourceFile(s.root, &sourceMap, file),
						"schema for version " + SchemaVersionToString(s.version) + " is unavailable: " + segSchemaError
						+ "; subtree not schema-validated");
					issue.line = s.startLine;
					issue.elementPath = ElementPath(s.root);
					issues_.push_back(std::move(issue));
					continue;
				}
				xmlDocPtr segDoc = xmlNewDoc(BAD_CAST "1.0");
				xmlNodePtr copy = xmlDocCopyNode(s.root, segDoc, 1);
				xmlDocSetRootElement(segDoc, copy);
				std::vector<ValidationIssue> segIssues;
				ErrorCollectContext segCtx;
				segCtx.issues = &segIssues;
				segCtx.mainFile = SourceFile(s.root, &sourceMap, file);
				segCtx.code = "SCHEMA";
				RunSchemaValidation(segSchema, segDoc, segCtx);
				xmlFreeDoc(segDoc);
				bool noGlobalDecl = false;
				for (const ValidationIssue& issue : segIssues) {
					if (issue.rawMessage.find("No matching global declaration") != std::string::npos) {
						noGlobalDecl = true;
						break;
					}
				}
				if (noGlobalDecl) {
					ValidationIssue issue = MakeIssue(IssueSeverity::Info, "NS_SEGMENT", SourceFile(s.root, &sourceMap, file),
						"subtree root <" + std::string(reinterpret_cast<const char*>(s.root->name))
						+ "> is not a global element declaration in the version " + SchemaVersionToString(s.version)
						+ " schema; subtree not schema-validated");
					issue.line = s.startLine;
					issue.elementPath = ElementPath(s.root);
					issues_.push_back(std::move(issue));
				} else {
					issues_.insert(issues_.end(), segIssues.begin(), segIssues.end());
				}
			}
		}
		return IsOK();
	}

	const std::vector<ValidationIssue>& XMLValidator::Issues() const {
		return issues_;
	}

	bool XMLValidator::IsOK() const {
		for (const ValidationIssue& issue : issues_) {
			if (issue.severity == IssueSeverity::Error) {
				return false;
			}
		}
		return true;
	}

	std::string XMLValidator::Error() const {
		return fatal_;
	}

	SchemaVersion XMLValidator::RootVersion() const {
		return rootVersion_;
	}

	std::string XMLValidator::RootNamespace() const {
		return rootNamespace_;
	}

	std::string XMLValidator::RootElement() const {
		return rootElement_;
	}

}
