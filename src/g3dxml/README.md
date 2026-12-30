## G3DXML

Geo3DML on XML.

Only read or write XML file encoded in UTF-8.

### XMLValidator

`g3dxml::XMLValidator` validates a Geo3DML XML document: well-formedness and
XSD schema (versions 1.0 / 2.0 / 2.x). The offline schema bundle lives in
`schemas/` (provenance, licenses and documented deviations: `schemas/NOTICE.md`)
and is embedded into the library at compile time; no network access is needed.

Behavior:

- XInclude is expanded before schema validation; the logical document is
  validated and issues are attributed to their source files.
- Mixed-version namespaces: each foreign-version subtree is validated against
  its own schema (segment validation); the mixing itself is a warning.
- https variants of the standard namespace URIs are recognized as aliases of
  the corresponding version and reported as warnings.
- Strict mode (`ValidationOptions::strict`) validates the whole document
  against the root element's version; mixing and https variants become errors.
- Issues are collected without short-circuiting (except fatal parse errors).
  Messages are English; applications localize via the issue `code`.

See `include/g3dxml/XMLValidator.h` for the API.
