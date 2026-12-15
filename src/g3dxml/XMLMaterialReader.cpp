#include <g3dxml/XMLMaterialReader.h>
#include <geo3dml/ImageDataURI.h>
#include <libxml/xmlreader.h>
#include <geo3dml/Utils.h>

using namespace g3dxml;

const std::string XMLMaterialReader::Element = "Material";
const std::string XMLMaterialReader::Element_PBRMaterial = "PBRMaterial";

XMLMaterialReader::XMLMaterialReader() :
	Element_DiffuseColor("DiffuseColor"),
	Element_Transparency("Transparency"),
	Element_Texture("Texture"),
	Element_BaseColor("BaseColor"),
	Element_EmissiveColor("EmissiveColor"),
	Element_BaseTexture("BaseTexture"),
	Element_NormalTexture("NormalTexture"),
	Element_OcclusionTexture("OcclusionTexture"),
	Element_Metallic("Metallic"), Element_Roughness("Roughness"), Element_SpecularColor("SpecularColor"), Element_IndexOfRefraction("IndexOfRefraction") {
}

XMLMaterialReader::~XMLMaterialReader() {
}

bool XMLMaterialReader::ReadMaterial(xmlTextReaderPtr reader, const std::string& materialTag, geo3dml::PBRMaterial& toMaterial) {
	double transparency = 0;
	bool hasTransparency = false;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, materialTag)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, Element_DiffuseColor)) {
				std::string diffuseColor;
				if (!XMLReaderHelper::TextNode(reader, Element_DiffuseColor, diffuseColor)) {
					SetStatus(false, diffuseColor);
					break;
				}
				char* end = nullptr;
				double r = strtod(diffuseColor.c_str(), &end);
				double g = strtod(end, &end);
				double b = strtod(end, nullptr);
				toMaterial.SetBaseColor(geo3dml::Color(r, g, b, 1.0));
			} else if (geo3dml::IsiEqual(localName, Element_Transparency)) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, Element_Transparency, v)) {
					SetStatus(false, v);
					break;
				}
				transparency = strtod(v.c_str(), nullptr);
				hasTransparency = true;
			} else if (geo3dml::IsiEqual(localName, Element_BaseColor)) {
				std::string baseColor;
				if (!XMLReaderHelper::TextNode(reader, Element_BaseColor, baseColor)) {
					SetStatus(false, baseColor);
					break;
				}
				char* end = nullptr;
				double r = strtod(baseColor.c_str(), &end);
				double g = strtod(end, &end);
				double b = strtod(end, &end);
				double a = strtod(end, nullptr);
				toMaterial.SetBaseColor(geo3dml::Color(r, g, b, a));
			} else if (geo3dml::IsiEqual(localName, Element_EmissiveColor)) {
				std::string emissiveColor;
				if (!XMLReaderHelper::TextNode(reader, Element_EmissiveColor, emissiveColor)) {
					SetStatus(false, emissiveColor);
					break;
				}
				char* end = nullptr;
				double r = strtod(emissiveColor.c_str(), &end);
				double g = strtod(end, &end);
				double b = strtod(end, nullptr);
				toMaterial.SetEmissiveColor(geo3dml::Color(r, g, b, 1.0));
			} else if (geo3dml::IsiEqual(localName, Element_BaseTexture)) {
				geo3dml::Texture tex;
				if (ReadTexture(reader, Element_BaseTexture, tex)) {
					toMaterial.SetBaseTexture(tex);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Texture)) {
				geo3dml::Texture tex;
				if (ReadTexture(reader, Element_Texture, tex)) {
					toMaterial.SetBaseTexture(tex);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_NormalTexture)) {
				geo3dml::Texture tex;
				if (ReadTexture(reader, Element_NormalTexture, tex)) {
					toMaterial.SetNormalTexture(tex);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_OcclusionTexture)) {
				geo3dml::Texture tex;
				if (ReadTexture(reader, Element_OcclusionTexture, tex)) {
					toMaterial.SetOcclusionTexture(tex);
				} else {
					break;
				}
			} else if (geo3dml::IsiEqual(localName, Element_Metallic)) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, Element_Metallic, v)) {
					SetStatus(false, v);
					break;
				}
				double metallic = strtod(v.c_str(), nullptr);
				toMaterial.SetMetallic(metallic);
			} else if (geo3dml::IsiEqual(localName, Element_Roughness)) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, Element_Roughness, v)) {
					SetStatus(false, v);
					break;
				}
				double roughness = strtod(v.c_str(), nullptr);
				toMaterial.SetRoughness(roughness);
			} else if (geo3dml::IsiEqual(localName, Element_SpecularColor)) {
				std::string specularColor;
				if (!XMLReaderHelper::TextNode(reader, Element_SpecularColor, specularColor)) {
					SetStatus(false, specularColor);
					break;
				}
				char* end = nullptr;
				double r = strtod(specularColor.c_str(), &end);
				double g = strtod(end, &end);
				double b = strtod(end, nullptr);
				toMaterial.SetSpecularColor(geo3dml::Color(r, g, b, 1.0));
			} else if (geo3dml::IsiEqual(localName, Element_IndexOfRefraction)) {
				std::string v;
				if (!XMLReaderHelper::TextNode(reader, Element_IndexOfRefraction, v)) {
					SetStatus(false, v);
					break;
				}
				double refraction = strtod(v.c_str(), nullptr);
				toMaterial.SetIndexOfRefraction(refraction);
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + materialTag);
		SetStatus(false, err);
	}
	if (hasTransparency) {
		const geo3dml::Color& baseColor = toMaterial.GetBaseColor();
		toMaterial.SetBaseColor(geo3dml::Color(baseColor.R(), baseColor.G(), baseColor.B(), 1.0 - transparency));
	}
	return IsOK();
}

bool XMLMaterialReader::ReadTexture(xmlTextReaderPtr reader, const std::string& texElemTag, geo3dml::Texture& texture) {
	geo3dml::GBSymbol gbSymbol;
	int status = xmlTextReaderRead(reader);
	while (status == 1) {
		const char* localName = (const char*)xmlTextReaderConstLocalName(reader);
		int nodeType = xmlTextReaderNodeType(reader);
		if (nodeType == XML_READER_TYPE_END_ELEMENT && geo3dml::IsiEqual(localName, texElemTag)) {
			break;
		} else if (nodeType == XML_READER_TYPE_ELEMENT) {
			if (geo3dml::IsiEqual(localName, "ImageURI") || geo3dml::IsiEqual(localName, "URI")) {
				std::string imageURI;
				if (XMLReaderHelper::TextNode(reader, localName, imageURI)) {
					if (geo3dml::ImageDataURI::HasOnlineScheme(imageURI)) {
						texture.SetImageURI(imageURI);
					} else if (XMLReaderHelper::IsRelativePath(imageURI)) {
						xmlDocPtr doc = xmlTextReaderCurrentDoc(reader);
						char* dir = nullptr;
						if (doc != nullptr && doc->URL != nullptr) {
							dir = xmlParserGetDirectory((const char*)doc->URL);
						}
						if (dir != nullptr) {
							char sep = '/';
#if defined(WIN32) && !defined(__CYGWIN__)
							sep = '\\';
#endif
							texture.SetImageURI(std::string(dir) + sep + imageURI);
							xmlFree(dir);
						} else {
							texture.SetImageURI(imageURI);
						}
					} else {
						texture.SetImageURI(imageURI);
					}
				} else {
					SetStatus(false, imageURI);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "MimeType")) {
				std::string mime;
				if (XMLReaderHelper::TextNode(reader, localName, mime)) {
					texture.SetImageMime(mime);
				} else {
					SetStatus(false, mime);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "WrapMode")) {
				std::string wrapMode;
				if (XMLReaderHelper::TextNode(reader, localName, wrapMode)) {
					if (geo3dml::IsiEqual(wrapMode, "None")) {
						texture.SetWrapMode(geo3dml::Texture::WrapMode::Default);
					} else if (geo3dml::IsiEqual(wrapMode, "Wrap")) {
						texture.SetWrapMode(geo3dml::Texture::WrapMode::Repeat);
					} else if (geo3dml::IsiEqual(wrapMode, "Mirror")) {
						texture.SetWrapMode(geo3dml::Texture::WrapMode::MirrorRepeat);
					} else if (geo3dml::IsiEqual(wrapMode, "Clamp")) {
						texture.SetWrapMode(geo3dml::Texture::WrapMode::ClampToEdge);
					} else if (geo3dml::IsiEqual(wrapMode, "Border")) {
						texture.SetWrapMode(geo3dml::Texture::WrapMode::ClampToBorder);
					}
				} else {
					SetStatus(false, wrapMode);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "BorderColor")) {
				std::string color;
				if (XMLReaderHelper::TextNode(reader, localName, color)) {
					char* end = nullptr;
					double r = strtod(color.c_str(), &end);
					double g = strtod(end, &end);
					double b = strtod(end, &end);
					double a = strtod(end, nullptr);
					texture.SetBorderColor(geo3dml::Color(r, g, b, a));
				} else {
					SetStatus(false, color);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Code")) {
				std::string gbSymCode;
				if (XMLReaderHelper::TextNode(reader, localName, gbSymCode)) {
					gbSymbol.SetCode(gbSymCode);
				} else {
					SetStatus(false, gbSymCode);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Stroke")) {
				std::string color;
				if (XMLReaderHelper::TextNode(reader, localName, color)) {
					char* end = nullptr;
					double r = strtod(color.c_str(), &end);
					double g = strtod(end, &end);
					double b = strtod(end, nullptr);
					gbSymbol.SetStrokeColor(geo3dml::Color(r, g, b, 1.0));
				} else {
					SetStatus(false, color);
					break;
				}
			} else if (geo3dml::IsiEqual(localName, "Fill")) {
				std::string color;
				if (XMLReaderHelper::TextNode(reader, localName, color)) {
					char* end = nullptr;
					double r = strtod(color.c_str(), &end);
					double g = strtod(end, &end);
					double b = strtod(end, nullptr);
					gbSymbol.SetFillColor(geo3dml::Color(r, g, b, 1.0));
				} else {
					SetStatus(false, color);
					break;
				}
			}
		}
		status = xmlTextReaderRead(reader);
	}
	if (!gbSymbol.IsEmpty()) {
		texture.SetGBSymbol(gbSymbol);
	}
	if (status != 1) {
		std::string err = XMLReaderHelper::FormatErrorMessageWithPosition(reader, "missing end element of " + texElemTag);
		SetStatus(false, err);
	}
	return IsOK();
}

