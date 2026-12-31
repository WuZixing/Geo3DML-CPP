Offline schema bundle for g3dxml::XMLValidator
==============================================

Contents and provenance:

1. geo3dml/1.0/*.xsd
   Geo3DML v1.0 (DD2015-06) XML Schema, from the Geo3DML standard
   repository (https://github.com/WuZixing/Geo3DML, branch v1), MIT License.

2. geo3dml/2.0/*.xsd
   Geo3DML 2.0 XML Schema, from the same repository (branch master),
   aligned with the association standard approval draft. MIT License.
   Namespace: http://www.iheg.cgs.gov.cn/Standard/geo3dml

3. geo3dml/2.x/*.xsd
   Derived from geo3dml/2.0 by replacing the target namespace with
   http://www.iheg.cgs.gov.cn/Standard/geo3dml/2.x (the g3dxml extension
   convention; g3dxml writes identical content models for 2.0 and 2.x).

4. gml/, gmlcov/, sweCommon/, se/, filter/, ic/, iso/
   OGC XML Schemas (GML 3.2.1 and 3.1.1, GMLCOV 1.0, SWE Common 2.0,
   SE 1.1.0, Filter 1.1.0, IC 2.0, ISO 19139:20070417), verbatim copies
   obtained via the 52North/common-xml mirror of http://schemas.opengis.net.
   Copyright (c) Open Geospatial Consortium. See the OGC license headers
   preserved in each file and
   http://www.opengeospatial.org/ogc/document (OGC Copyright Notice and
   Disclaimers: http://www.opengeospatial.org/ogc/legal).

5. xml.xsd, xml2009.xsd, xlink.xsd
   W3C XML Schema documents (http://www.w3.org/2001/xml.xsd,
   http://www.w3.org/2009/01/xml.xsd, http://www.w3.org/1999/xlink.xsd).
   Copyright (c) W3C. Distributed under the W3C Document License /
   W3C Software Notice and License; see https://www.w3.org/copyright/.

Modifications:
- Absolute schemaLocation URLs were rewritten to relative paths within
  this bundle so that validation works fully offline. No semantic changes
  were made to the schema documents.
- geo3dml/2.0 is synced with upstream commit 4bccbd0 (2026-12-31,
  "允许Geo3DProjectMetadataType:ProjectInfo为空"): ProjectInfo is optional
  (minOccurs="0") in Geo3DProjectMetadataType. The earlier syntax fixes
  (0907245, 8f9b2da) are included. Note: Geo3DProjectType has no direct
  Description child; Description belongs to the metadata type
  (AbstractGeo3DMetadataType). The standard text (doc 6.0) was corrected
  accordingly. The bundle now matches upstream semantically; no pending
  deviations.
