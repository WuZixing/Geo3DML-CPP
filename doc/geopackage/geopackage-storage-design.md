# Geo3DML数据的GeoPackage存储技术方案

版本：v0.14.4
日期：2026-12-13
状态：设计草案
上游文档：doc/local-only/geopackage/geopackage-feasibility.md（可行性评估，路线B）

## 1. 概述

### 1.1 目标与范围

本方案定义以GeoPackage为容器存储Geo3DML三维地质模型的完整技术设计，覆盖：

- 表设计（核心标准表、已采纳扩展表、自定义扩展表）；
- 模型元数据的存储；
- 模型数据的存储：坐标系、工程-模型-地图-图层层级、要素与要素属性、几何对象、属性场、要素关系、可视化参数；
- 需要自定义开发的扩展与读写模块。

适用数据范围：本仓库 geo3dml 命名空间定义的全部对象，兼容Geo3DML v1.0（中国地质调查局标准，XML命名空间 http://www.cgs.gov.cn/geo3dml ）与v2.x（中国地理信息协会标准）。

### 1.2 总体策略

采用"核心标准合规 + 注册自定义扩展"的混合路线：

1. 属性数据、2D/2.5D几何、字段语义、元数据、坐标参照系、纹理媒体关联，按GeoPackage核心标准与已采纳扩展存储，保证QGIS/GDAL等通用工具可读写这部分内容。
2. 三维几何（TIN及六类体几何）、属性场、要素关系、工程层级、样式等核心标准无法表达的内容，以自定义扩展 `geo3dml_3d` 的注册表存储；几何采用Geo3DML标准WKB扩展编码（见8.4），无损往返。
3. 一个GeoPackage文件对应一个Geo3DML工程（Project）或一个独立模型（Model），替代原XML方案的多文件XInclude组织方式。

### 1.3 规范性引用

| # | 文档 | 说明 |
|---|---|---|
| 1 | [OGC 12-128r19，GeoPackage Encoding Standard 1.4.0（2024-02-06发布）](https://docs.ogc.org/is/12-128r19/12-128r19.html) | 容器、要素表、attributes表、扩展机制、Annex F注册扩展 |
| 2 | [OGC 18-000，GeoPackage Related Tables Extension 1.0](https://docs.ogc.org/is/18-000/18-000.html) | 表间关系与媒体关联（2019年采纳，1.3起并入主标准Annex F.12） |
| 3 | GeoPackage Metadata / Schema / CRS WKT 扩展（12-128r19 Annex F.8/F.9/F.10） | 元数据、字段语义、WKT2坐标参照系 |
| 4 | OGC 18-010r7，CRS WKT2:2019 | definition_12_063列在需要时使用的WKT语法（如动态CRS构造） |
| 5 | Geo3DML v1.0 / v2.x 标准 | 数据模型与XML编码语义 |
| 6 | ISO 13249-3（SQL/MM）WKB编码 | 核心几何的二进制载荷 |

### 1.4 影响设计的关键标准事实

| # | 事实 | 设计后果 |
|---|---|---|
| 1 | 核心几何类型仅8种线性类型（GEOMETRY、POINT、LINESTRING、POLYGON、MULTIPOINT、MULTILINESTRING、MULTIPOLYGON、GEOMETRYCOLLECTION） | TIN与体几何不能进入要素表几何列的核心编码 |
| 2 | Annex F.1非线性几何扩展仅覆盖CircularString、CompoundCurve、CurvePolygon、MultiCurve、MultiSurface、Curve、Surface，不含TIN/POLYHEDRALSURFACE | 不能借用F.1存储TIN |
| 3 | Annex F.2"用户自定义几何类型的GeoPackageBinary编码扩展"已于2016-08-15被SWG从标准中移除（互操作性原因） | ExtendedGeoPackageBinary（flags bit5=1）路线不可用，三维几何必须走自定义表+BLOB |
| 4 | attributes表必须具有INTEGER PRIMARY KEY AUTOINCREMENT列（Requirement 119） | 所有自定义数据表统一使用 id INTEGER PRIMARY KEY AUTOINCREMENT |
| 5 | RTree空间索引扩展（gpkg_rtree_index）仅二维，且RTree坐标为32位浮点 | 三维索引需自定义；大坐标值索引包络需外扩并精确复核 |
| 6 | gpkg_geometry_columns的z/m列取值：0禁止、1必须、2可选 | 带Z的核心几何声明z=2、m=0 |
| 7 | F.4几何类型触发器、F.5几何SRS触发器扩展已被弃用 | 几何类型/SRS一致性由读写层校验，不建这两类触发器 |
| 8 | Related Tables Extension的relation_name限media、simple_attributes、features、attributes、tiles或 x-<author>_<name> 形式 | 纹理用标准media类；地质要素关系语义超出RTE表达能力，用自定义表 |
| 9 | 1.4放宽Requirement 4：GeoPackage与Extended GeoPackage的区分不再被强调，RTree索引与CRS WKT扩展成为事实上的必备组件 | 本方案这类扩展密集型文件的合规地位更明确；仍按扩展机制完整注册 |
| 10 | 1.4重构RTree索引触发器：update1、update3弃用，由update5（替代update3）与update6+update7（替代update1，兼容UPSERT）取代 | 必须创建1.4触发器组（insert、update2、update4、update5、update6、update7、delete），不得创建弃用触发器 |
| 11 | Requirement 152（1.3引入，1.4沿用）：空几何须置空标志、包络指示为0，空Point以IEEE-754 quiet NaN坐标编码 | 核心几何编码器按此实现，避免1.3+读取器误判空几何 |

### 1.5 容器约定

| # | 项 | 取值 |
|---|---|---|
| 1 | PRAGMA application_id | 0x47504B47（"GPKG"） |
| 2 | PRAGMA user_version | 10400（GeoPackage 1.4.0，五位数编码：主版本×10000+次版本×100+修订号；与GDAL 3.11+默认输出版本一致） |
| 3 | 编码 | UTF-8（SQLite默认） |
| 4 | PRAGMA foreign_keys | ON（读写会话均开启） |
| 5 | 日志模式 | 写入期DELETE或WAL；交付文件建议VACUUM后DELETE模式 |
| 6 | 文件扩展名 | .gpkg |
| 7 | 媒体类型 | application/geopackage+sqlite3（1.3起注册） |

## 2. 扩展注册与命名约定

### 2.1 自定义扩展定义

| # | 项 | 内容 |
|---|---|---|
| 1 | 扩展名 | geo3dml_3d |
| 2 | 作者 | Geo3DML-CPP项目 |
| 3 | definition URI | 扩展规范文档发布地址（发布前以 https://github.com/WuZixing/Geo3DML-CPP 占位，发布后替换） |
| 4 | scope | read-write（索引类表为write-only） |
| 5 | 版本 | 扩展自身版本记录于 g3d_info 表，独立于GeoPackage容器版本 |

### 2.2 gpkg_extensions注册清单

| # | table_name | column_name | extension_name | scope |
|---|---|---|---|---|
| 1 | gpkg_metadata | NULL | gpkg_metadata | read-write |
| 2 | gpkg_metadata_reference | NULL | gpkg_metadata | read-write |
| 3 | gpkg_data_columns | NULL | gpkg_schema | read-write |
| 4 | gpkg_data_column_constraints | NULL | gpkg_schema | read-write |
| 5 | gpkg_spatial_ref_sys | definition_12_063 | gpkg_crs_wkt | read-write |
| 6 | 各要素表 | geom | gpkg_rtree_index | write-only |
| 7 | gpkgext_relations | NULL | related_tables | read-write |
| 8 | g3d_style_texture | NULL | related_tables | read-write |
| 9 | 各自定义表（g3d_*） | NULL | geo3dml_3d | read-write |
| 10 | rtree_g3d_shape_bbox | NULL | geo3dml_3d | write-only |

definition列取值：标准扩展用各自规范URL，优先使用1.4版永久链接（如 http://www.geopackage.org/spec140/#extension_metadata ）；geo3dml_3d用2.1节URI。

### 2.3 命名约定

1. 自定义表一律以 `g3d_` 为前缀；RTree索引表按标准模板 `rtree_<表名>_<列名>`。
2. 要素表名：`fc_<净化后的要素类名>_<g3d_feature_class.id>`（末段为要素类注册行的整型主键）。净化规则：仅保留 [A-Za-z0-9_]，其余字符替换为 `_`；首字符为数字时前置 `t`；总长截断至64字符。物理表名与Geo3DML要素类的对应关系记录于 g3d_feature_class.table_name。
3. 要素表保留列：`fid`、`g3d_id`、`g3d_name`、`geom`。属性列一律命名为 `f_<Field.Name>`：不检查与保留列的冲突、不检查标识符合法性、不做净化，全部字段列统一加前缀 `f_`（结构上即避免与保留列冲突）；Field.Name原样保留，DDL中以引号标识符（双引号）书写以容纳任意字符。原始字段名记录于gpkg_data_columns.name。若两个字段名在SQLite标识符比较下重名（ASCII不区分大小写），CREATE TABLE执行失败并报错。
4. 对象标识：Geo3DML对象继承gml:AbstractGMLType（GML 3.2.1），其gml:id为xs:ID类型（NCName），标准不要求UUID——标准文档示例即使用"s1-LineString-21"这类标识，本仓库样例数据恰为UUID。因此：
   - 各对象表以 `g3d_id TEXT NOT NULL UNIQUE` 列存储gml:id原始字符串，逐字保留、区分大小写，不做任何规范化（不转小写、不补前缀、不校验格式）；存储层将ID视为不透明字符串，NCName格式合法性属XML层问题，由g3dxml处理。
   - 跨表引用列命名为 `<对象>_g3d_id`（如project_g3d_id、model_g3d_id、target_shape_g3d_id），值为目标对象的g3d_id；整型 id/fid 仅作容器内主键与行级元数据引用。
   - 唯一性范围：xs:ID在XML文档内唯一。一个GeoPackage对应一个工程文档，对象ID须包内按类型唯一；要素ID须跨全部要素表唯一（SQLite无法跨表约束，由写入端校验）。导入多个来源文件发生ID冲突时报错，不静默改写。
   - g3d_texture在Geo3DML中无对应gml:id，其g3d_id为内部生成的标识符（可用Object::NewID()），仅用于容器内引用与纹理URI。
5. 颜色：TEXT，格式 `#RRGGBBAA`（8位分量十六进制，与 geo3dml::Color 内部表示一致，无损）。
6. 顺序：凡Geo3DML中有序的集合（模型、要素类、图层、样式、关系目标、光源等）以 `ordinal` 列（从0开始）保持顺序。

## 3. 表设计总览

### 3.1 表清单

| # | 表名 | 类别 | 用途 | 登记gpkg_contents |
|---|---|---|---|---|
| 1 | gpkg_spatial_ref_sys | 核心 | 坐标参照系（含WKT2列） | 否（系统表） |
| 2 | gpkg_contents | 核心 | 内容登记 | 否（系统表） |
| 3 | gpkg_geometry_columns | 核心 | 几何列登记 | 否（系统表） |
| 4 | gpkg_extensions | 核心 | 扩展注册 | 否（系统表） |
| 5 | fc_*（每要素类一张） | 核心要素表 | 要素属性与核心几何 | 是，features |
| 6 | gpkg_data_columns | Schema扩展 | 字段标题/描述/约束 | 否 |
| 7 | gpkg_data_column_constraints | Schema扩展 | 字段值约束 | 否 |
| 8 | gpkg_metadata | Metadata扩展 | 元数据文档 | 否 |
| 9 | gpkg_metadata_reference | Metadata扩展 | 元数据引用 | 否 |
| 10 | gpkgext_relations | RTE | 关系登记（纹理媒体） | 否 |
| 11 | g3d_style_texture | RTE映射表 | 样式-纹理关联 | 否 |
| 12 | g3d_info | 自定义 | 扩展版本与容器级信息 | 否 |
| 13 | g3d_crs_source | 自定义 | Geo3DML原始CRS信息 | 否 |
| 14 | g3d_project | 自定义 | 工程 | 否 |
| 15 | g3d_model | 自定义 | 模型 | 是，attributes |
| 16 | g3d_feature_class | 自定义 | 要素类注册与三维外包盒 | 否 |
| 17 | g3d_map | 自定义 | 三维地质图 | 否 |
| 18 | g3d_layer | 自定义 | 图层 | 否 |
| 19 | g3d_shape | 自定义 | 几何注册与扩展几何BLOB | 否 |
| 20 | g3d_field_meta | 自定义 | 字段扩展语义（Uom/NoData等） | 否 |
| 21 | g3d_property | 自定义 | 属性场 | 否 |
| 22 | g3d_property_field | 自定义 | 属性场字段定义 | 否 |
| 23 | g3d_property_values | 自定义 | 属性场值（列式BLOB） | 否 |
| 24 | g3d_property_values_chunk | 自定义 | 大属性值数组BLOB分块 | 否 |
| 25 | g3d_feature_relation | 自定义 | 要素关系 | 否 |
| 26 | g3d_relation_target | 自定义 | 关系目标要素 | 否 |
| 27 | g3d_style | 自定义 | 样式（XML片段BLOB） | 是，attributes |
| 28 | g3d_layer_style | 自定义 | 图层-样式绑定 | 否 |
| 29 | g3d_texture | 自定义（RTE媒体表） | 纹理图像与图例符号 | 是，attributes |
| 30 | g3d_scene_style | 自定义 | 场景样式 | 否 |
| 31 | g3d_light | 自定义 | 光源 | 否 |
| 32 | rtree_<要素表>_geom | 标准索引 | 要素二维空间索引 | 否 |
| 33 | rtree_g3d_shape_bbox | 自定义索引 | 几何三维空间索引 | 否 |

说明：g3d_style与g3d_texture因参与RTE关系，按RTE Requirement 5/6必须登记gpkg_contents（data_type='attributes'）；g3d_model因模型元数据对其做row级引用，按Metadata扩展Requirement 97必须登记gpkg_contents（data_type='attributes'）；其余g3d_*表属扩展内部表，不登记，避免在GIS软件图层列表中产生噪声。

### 3.2 关联关系概要

```
g3d_project 1─N g3d_model 1─N g3d_feature_class 1─1 fc_*（物理要素表）
g3d_project 1─N g3d_map   1─N g3d_layer N─1 g3d_feature_class
g3d_layer   1─N g3d_layer_style N─1 g3d_style 1─N g3d_style_texture N─1 g3d_texture
fc_*行      1─1 g3d_shape（几何注册） 1─N g3d_property 1─N g3d_property_values
g3d_model   1─N g3d_feature_relation 1─N g3d_relation_target
g3d_project 1─1 g3d_scene_style 1─N g3d_light
gpkg_metadata ← gpkg_metadata_reference（geopackage级→工程；row级→g3d_model行）
```

## 4. 坐标系存储

### 4.1 存储位置

1. 标准表 gpkg_spatial_ref_sys：srs_name、srs_id、organization、organization_coordsys_id、definition（WKT1）、description。
2. CRS WKT扩展列 definition_12_063：WKT2定义，可表达复合坐标系与垂直分量。按1.4 Annex F.10，优先使用OGC 12-063r5（WKT2:2015）与18-010r7（WKT2:2019）的公共语法，仅在必要时（如动态CRS构造）使用18-010r7独有语法；两列均有值时definition_12_063优先。
3. 自定义表 g3d_crs_source：无损保留Geo3DML元数据中的原始CRS字符串。

```sql
CREATE TABLE g3d_crs_source (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  srs_id INTEGER NOT NULL REFERENCES gpkg_spatial_ref_sys(srs_id),
  geo3dml_crs_id TEXT,
  geo3dml_crs_param TEXT,
  vertical_category TEXT,
  vertical_value TEXT
);
CREATE INDEX idx_g3d_crs_source_srs_id ON g3d_crs_source (srs_id);
```

### 4.2 Geo3DML CRS到srs_id的映射规则

Geo3DML的CRS信息位于ModelMetadata：CoordRefSysID（字符串标识）、CoordRefSysParam、VerticalRefSysCategory、VerticalRefSysValue。映射规则：

| # | 输入情形 | 处理 |
|---|---|---|
| 1 | 可解析为EPSG代码（如"EPSG:4326"、"urn:ogc:def:crs:EPSG::4326"） | srs_id=EPSG代码，organization='EPSG'，organization_coordsys_id=代码；definition/definition_12_063取内置WKT库 |
| 2 | 已知投影/地理CRS但非EPSG编号 | 按名称匹配内置WKT库；匹配成功按情形1处理 |
| 3 | 局部工程坐标系（无公共定义） | 分配自定义srs_id（从1000000起递增），organization='Geo3DML'；definition写WKT1 LOCAL_CS，definition_12_063写WKT2 ENGCRS（工程坐标系，基准面名称取CRS标识） |
| 4 | 无法识别且无WKT来源 | 写入失败并报错（不静默使用undefined）；Writer选项允许调用者显式提供WKT |

CoordRefSysID为权威名（如"EPSG"）且CoordRefSysParam为数字代码时，组合为EPSG代码按情形1处理（Geo3DML样例数据即此形式，如Identifier="EPSG"、Parameter="4526"）。EPSG引用支持"EPSG:<代码>"、"urn:ogc:def:crs:EPSG:<版本>:<代码>"、"http(s)://www.opengis.net/def/crs/EPSG/<版本>/<代码>"三种写法，不区分大小写。非空且无法按情形1/2识别的标识按情形3处理；标识非空但无法识别且无显式WKT时按情形4报错。CoordRefSysID与CoordRefSysParam均为空（源数据缺少CRS元数据）时取srs_id=-1（undefined Cartesian），不臆造WKT。

垂直参照系：VerticalRefSysCategory/Value原样存入g3d_crs_source；若能识别为已知垂直CRS（如EPSG高程基准），在definition_12_063中构造COMPD_CRCS复合坐标系（水平分量+VERTCRS垂直分量）；否则仅保留原始字符串，不臆造WKT。

### 4.3 WKT来源

内置常用CRS的WKT1/WKT2对照库（构建期从PROJ/GDAL数据生成，源码内嵌，避免运行时依赖GDAL）；覆盖EPSG:4326、4979、常用高斯-克吕格/UTM投影带、CGCS2000系列。未覆盖的代码允许Writer选项注入WKT。

### 4.4 关联约定

1. CRS以模型为粒度：一个Model内全部要素类共用其CRS；要素表gpkg_geometry_columns.srs_id、gpkg_contents.srs_id、g3d_shape.srs_id均取该值。
2. 必备行：srs_id=-1（undefined Cartesian，organization NONE）、0（undefined geographic）、4326（WGS84）按标准预置。
3. 同一文件内多个模型使用同一水平CRS时共享同一srs_id行；g3d_crs_source按完整原始字符串（水平+垂直）去重，水平CRS相同而垂直元数据不同时按模型保留多行；水平CRS原始字符串冲突时报错，以首次写入为准。
4. 不采纳CRS WKT 1.1扩展（OGC 21-057，扩展名gpkg_crs_wkt_1_1）及其epoch列：地质模型使用静态或局部坐标系，无动态CRS坐标历元需求。仅注册gpkg_crs_wkt（1.4 Annex F.10）。将来如需支持动态CRS，可升级为该扩展并增加epoch DOUBLE列。
5. 除srs_id为0或-1的行外，definition与definition_12_063至少一列须为有效定义（1.4 Annex F.10要求）；本方案两列均写入有效值。

## 5. 模型元数据存储

### 5.1 存储策略

采用"XML片段为权威 + 关键列反范式化"的双层存储：

1. 权威存储：Metadata扩展表 gpkg_metadata，metadata列存Geo3DML元数据XML片段（UTF-8），mime_type='text/xml'，md_standard_uri=Geo3DML命名空间URI（v1为 http://www.cgs.gov.cn/geo3dml ，v2以实际标准命名空间为准）。XML片段与Geo3DML标准元素一一对应，保证无损往返。
2. 查询便利：将常用元数据字段反范式化为 g3d_project / g3d_model 的列（见6.2、6.3），每次写入时从元数据对象重新生成。读取时以gpkg_metadata中的XML为准重建元数据对象，反范式列仅供SQL查询与外部工具浏览。
3. 可选增强（二期）：由Geo3DML元数据派生ISO 19115记录，作为第二条gpkg_metadata行（md_standard_uri='http://www.isotc211.org/2005/gmd'），提升通用GIS元数据互操作；不替代权威存储。

### 5.2 元数据文档与引用登记

| # | 元数据对象 | gpkg_metadata.md_scope | gpkg_metadata_reference.reference_scope | table_name | row_id_value | md_parent_id |
|---|---|---|---|---|---|---|
| 1 | ProjectMetadata | dataset | geopackage | NULL | NULL | NULL |
| 2 | ModelMetadata | dataset | row | g3d_model | 模型行id | 工程元数据id |

timestamp列写ISO 8601当前时间，格式遵循YYYY-MM-DDTHH:MM:SS.SSSZ严格模板（1.4保留Requirement 5的DATETIME格式要求，放宽提案已被撤回）。独立模型包（无工程）时，模型元数据reference_scope仍为row，md_parent_id为NULL。按Metadata扩展Requirement 97，geopackage级引用的table_name/column_name/row_id_value须为NULL；row级引用的table_name须已登记gpkg_contents，故g3d_model登记为attributes表（见3.1）。

### 5.3 元数据字段映射

AbstractMetadata（工程与模型共用）：

| # | Geo3DML字段 | XML片段元素 | 反范式列位置 |
|---|---|---|---|
| 1 | Description | Description | g3d_project.description / g3d_model.description |
| 2 | ResponsibleIndividualName | ResponsibleIndividualName | 两表 responsible_individual |
| 3 | ResponsibleOrganisationName | ResponsibleOrganisationName | 两表 responsible_organisation |
| 4 | ContactPhone | ContactPhone | 两表 contact_phone |
| 5 | ContactAddress | ContactAddress | 两表 contact_address |
| 6 | ContactEmail | ContactEmail | 两表 contact_email |

ProjectMetadata专有：

| # | Geo3DML字段 | 反范式列（g3d_project） |
|---|---|---|
| 1 | ProjectName | project_name |
| 2 | ProjectCode | project_code |
| 3 | StartDate | start_date |
| 4 | CompleteDate | complete_date |
| 5 | Contractor | contractor |

ModelMetadata专有：

| # | Geo3DML字段 | 反范式列（g3d_model） |
|---|---|---|
| 1 | DateStamp（含isDateTime标志） | date_stamp、date_stamp_is_datetime |
| 2 | Version | version |
| 3 | ToolName | tool_name |
| 4 | ToolVersion | tool_version |
| 5 | TopicCategory | topic_category |
| 6 | CoordRefSysID | crs_id（另见g3d_crs_source） |
| 7 | CoordRefSysParam | 仅g3d_crs_source |
| 8 | VerticalRefSysCategory | 仅g3d_crs_source |
| 9 | VerticalRefSysValue | 仅g3d_crs_source |

### 5.4 XML片段序列化

元数据XML片段由g3dsqlite内置的轻量序列化器生成/解析（元素结构与g3dxml的元数据读写保持一致），不依赖完整XML文档上下文。片段示例：

```xml
<Metadata xmlns="http://www.cgs.gov.cn/geo3dml">
  <Description>示例模型</Description>
  <DateStamp isDateTime="true">2013-11-13T14:20:33</DateStamp>
  <Version>1.0</Version>
  <ToolName>示例建模工具</ToolName>
  <CoordinateReferenceSystem>
    <Identifier>EPSG:4326</Identifier>
  </CoordinateReferenceSystem>
  <VerticalReferenceSystem>
    <Category>...</Category>
    <ReferenceSystem>...</ReferenceSystem>
  </VerticalReferenceSystem>
</Metadata>
```

具体元素名与属性以g3dxml现有元数据读写实现为准，开发时对齐，保证XML→GeoPackage→XML往返一致。

## 6. 工程-模型-地图-图层层级

### 6.1 约定

1. 一个文件至多一个工程（g3d_project至多一行）；独立模型包允许g3d_project为空，模型的project_g3d_id为NULL。
2. 层级引用用g3d_id；物理要素表通过g3d_feature_class.table_name关联。
3. Map/Layer不复制要素数据，仅通过feature_class_g3d_id绑定要素类（与geo3dml::Layer的绑定语义一致），读取后调用Project::BindFeatureClassesToLayers重建指针绑定。
4. Actor为派生运行时对象，不持久化（见11.5）。

### 6.2 g3d_project

```sql
CREATE TABLE g3d_project (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  project_name TEXT,
  project_code TEXT,
  start_date TEXT,
  complete_date TEXT,
  contractor TEXT,
  description TEXT,
  responsible_individual TEXT,
  responsible_organisation TEXT,
  contact_phone TEXT,
  contact_address TEXT,
  contact_email TEXT
);
```

### 6.3 g3d_model

```sql
CREATE TABLE g3d_model (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  project_g3d_id TEXT REFERENCES g3d_project(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  model_type TEXT NOT NULL DEFAULT 'Other'
    CHECK (model_type IN ('Other','Drill','Section','3DModel','Isogram')),
  version TEXT,
  tool_name TEXT,
  tool_version TEXT,
  topic_category TEXT,
  date_stamp TEXT,
  date_stamp_is_datetime INTEGER NOT NULL DEFAULT 0,
  crs_id TEXT,
  srs_id INTEGER REFERENCES gpkg_spatial_ref_sys(srs_id),
  description TEXT,
  responsible_individual TEXT,
  responsible_organisation TEXT,
  contact_phone TEXT,
  contact_address TEXT,
  contact_email TEXT
);
```

model_type取值与geo3dml::Model::ModelTypeToName一致。

### 6.4 g3d_feature_class

```sql
CREATE TABLE g3d_feature_class (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  model_g3d_id TEXT NOT NULL REFERENCES g3d_model(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  table_name TEXT NOT NULL UNIQUE,
  min_x DOUBLE, min_y DOUBLE, min_z DOUBLE,
  max_x DOUBLE, max_y DOUBLE, max_z DOUBLE
);
```

外包盒六列存储三维范围（gpkg_contents仅二维）；空要素类六列为NULL。

### 6.5 g3d_map与g3d_layer

```sql
CREATE TABLE g3d_map (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  project_g3d_id TEXT REFERENCES g3d_project(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  description TEXT
);

CREATE TABLE g3d_layer (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  map_g3d_id TEXT NOT NULL REFERENCES g3d_map(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  name TEXT,
  feature_class_g3d_id TEXT REFERENCES g3d_feature_class(g3d_id)
);
```

## 7. 要素与要素属性存储

### 7.1 要素表结构

每个FeatureClass对应一张物理要素表（核心标准features类型）：

```sql
CREATE TABLE fc_<name>_<id> (
  fid INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  g3d_name TEXT,
  geom BLOB,
  -- 以下按Field定义逐列生成，列名统一为 f_<Field.Name>，以引号标识符书写
  "f_<Field.Name>" <TEXT|INTEGER|REAL>
);
```

| # | 列 | 来源 | 说明 |
|---|---|---|---|
| 1 | fid | 容器主键 | 标准要求的整型自增主键 |
| 2 | g3d_id | Feature.GetID() | Geo3DML要素ID（gml:id原始字符串），跨表引用键 |
| 3 | g3d_name | Feature.GetName() | 要素名称 |
| 4 | geom | Feature.GetGeometry() | 核心类型几何的Standard GeoPackage Binary；扩展类型几何为NULL（见第8章） |
| 5 | 属性列 | Feature.fieldValues_ | 每Field一列，列名f_<Field.Name>（见2.3） |

### 7.2 Field到列的映射

| # | Field.ValueType | SQLite列类型 | 值存储 | 备注 |
|---|---|---|---|---|
| 1 | Text | TEXT | UTF-8字符串 | |
| 2 | Category | TEXT | 类别名字符串 | 预定义类别集合已知时可选建enum约束 |
| 3 | Integer | INTEGER | 32位整数 | |
| 4 | Double | REAL | 64位浮点 | 无损 |
| 5 | Boolean | INTEGER | 0/1 | |
| 6 | Object | TEXT | 序列化文本 | Geo3DML对象值无关系型对应；写入时序列化，读取时还原；无法序列化的值报错 |

值语义约定：

1. NULL表示要素未提供该字段值（fieldValues_中无键）。
2. NoData哨兵值按原值存储（不转为NULL），哨兵定义记录于g3d_field_meta.no_data_value，与Geo3DML语义一致，保证往返无损。
3. 字段定义（Field对象）不随要素行存储，统一见7.3。

### 7.3 字段语义登记

Schema扩展（gpkg_data_columns）：

| # | gpkg_data_columns列 | 取值 |
|---|---|---|
| 1 | table_name / column_name | 物理表名/列名 |
| 2 | name | Field.Name（原始字段名） |
| 3 | title | Field.Label |
| 4 | description | Field.Description |
| 5 | mime_type | NULL（非BLOB列） |
| 6 | constraint_name | 可选，指向gpkg_data_column_constraints |

自定义补充表（Schema扩展无值类型/Uom/Definition/NoData槽位）。Field.Name/Label/Description以gpkg_data_columns.name/title/description为权威，本表不重复存储，两表按(table_name, column_name)关联：

```sql
CREATE TABLE g3d_field_meta (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  table_name TEXT NOT NULL,
  column_name TEXT NOT NULL,
  value_type TEXT NOT NULL
    CHECK (value_type IN ('Text','Integer','Double','Boolean','Category','Object')),
  uom TEXT,
  definition TEXT,
  no_data_value TEXT,
  UNIQUE(table_name, column_name)
);
```

### 7.4 内容登记与几何列声明

1. gpkg_contents：data_type='features'，identifier=要素类g3d_id，description=要素类名，min_x/min_y/max_x/max_y=要素类二维外包盒，srs_id=模型CRS，last_change由触发器维护。
2. gpkg_geometry_columns：column_name='geom'，z=2，m=0；geometry_type_name按要素类内几何类型确定：

| # | 要素类几何构成 | geometry_type_name |
|---|---|---|
| 1 | 全部为同一核心类型 | 该类型名（POINT/LINESTRING/MULTIPOINT/MULTILINESTRING） |
| 2 | 多种核心类型混合 | GEOMETRY |
| 3 | 含扩展类型（TIN/体几何） | GEOMETRY（扩展类型几何在geom列为NULL，实体见g3d_shape） |

3. 要素ID属性：Geo3DML样式规则中字段名"gml:id"（StyleRule::GetFieldOfFeatureID）在读取端映射到g3d_id列参与规则匹配；写出端还原为"gml:id"。

## 8. 几何对象存储

### 8.1 双轨策略

| # | 几何类型 | 存储位置 | 编码 |
|---|---|---|---|
| 1 | Point、LineString、MultiPoint、MultiLineString | 要素表geom列 | Standard GeoPackage Binary（GP头+WKB XYZ） |
| 2 | Annotation | 要素表geom列（MULTIPOINT Z）+ g3d_shape.params（标注文本） | 同上 |
| 3 | TIN、MultiTIN、CornerPointGrid、CuboidVolume、TetrahedronVolume、TriangularPrismVolume、TruncatedRegularGrid、RectifiedGrid | g3d_shape.shape | Geo3DML标准WKB扩展格式（见8.4）；RectifiedGrid仅params |

所有几何对象（含核心类型）均在g3d_shape登记一行，作为几何注册表：统一承载几何对象ID（g3d_id，即属性场的TargetShape引用键）、类型、外包盒、参数。核心类型行shape为NULL，读取时从要素表geom列取几何。

### 8.2 g3d_shape

```sql
CREATE TABLE g3d_shape (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  feature_table TEXT NOT NULL,
  feature_fid INTEGER NOT NULL,
  kind TEXT NOT NULL,
  srs_id INTEGER REFERENCES gpkg_spatial_ref_sys(srs_id),
  params TEXT,
  shape BLOB,
  compressed INTEGER NOT NULL DEFAULT 0,
  min_x DOUBLE, min_y DOUBLE, min_z DOUBLE,
  max_x DOUBLE, max_y DOUBLE, max_z DOUBLE,
  UNIQUE(feature_table, feature_fid)
);
```

kind取值：Point、LineString、MultiPoint、MultiLineString、Annotation、TIN、MultiTIN、CornerPointGrid、CuboidVolume、TetrahedronVolume、TriangularPrismVolume、TruncatedRegularGrid、RectifiedGrid（与ObjectFactory几何类型名一致）。

shape列存储Geo3DML标准WKB扩展格式字节流（见8.4），整段存于单一BLOB，不分块；compressed=1表示该字节流经zlib压缩，读取时先解压再按WKB解析。核心类型行shape为NULL。

### 8.3 Standard GeoPackage Binary（核心类型）

GP头布局（小端）：

| # | 偏移 | 大小 | 内容 |
|---|---|---|---|
| 1 | 0 | 2 | magic "GP" |
| 2 | 2 | 1 | version=0 |
| 3 | 3 | 1 | flags：bit0-2包络指示（2=XYZ包络），bit3字节序（1=小端），bit4空几何标志，bit5=0（Standard） |
| 4 | 4 | 4 | srs_id（int32） |
| 5 | 8 | 48 | 包络：minx、maxx、miny、maxy、minz、maxz（6个double，包络指示=2时） |
| 6 | 56 | 变长 | WKB载荷（ISO 13249-3，Z类型码：Point=1001、LineString=1002、MultiPoint=1004、MultiLineString=1005） |

坐标一律double，三维坐标完整保留。空几何按Requirement 152编码：flags bit4（空标志）置1，包络指示为0（不写包络）；空Point的WKB载荷仍按PointZ类型写出，各坐标值置IEEE-754 quiet NaN（小端0x000000000000f87f，大端0x7ff8000000000000）。

### 8.4 Geo3DML标准WKB扩展格式（扩展类型）

扩展几何的BLOB编码采用Geo3DML标准自身定义的几何数据WKB扩展格式（见 ../../Geo3DML/doc/8.0-几何数据模块.md §8.4.2、表18），不使用项目私有编码。geo3dml_3d扩展仅定义容器级约定（存储表、压缩、MultiTIN集合表示等），编码本身遵从标准。存储形态为原始WKB二进制字节流（BLOB）；Base64仅用于XML base64Binary嵌入/导出时的转换，不是存储形态。

（1）类型代码（标准表18）与kind对应：

| # | kind（g3d_shape.kind） | wkbType | 标准结构 |
|---|---|---|---|
| 1 | TIN | 9111 | WKBGeoTin（顶点WKBVertex=9101，三角形WKBTriangle=9112） |
| 2 | MultiTIN | 7（GeometryCollection） | 标准WKB GeometryCollection，成员为WKBGeoTin（见约定3） |
| 3 | CornerPointGrid | 9117 | WKBGeoCornerPointGrid（Pillar=9118，Cell=9119） |
| 4 | CuboidVolume | 9115 | WKBGeoCuboidVolume（Cuboid=9116） |
| 5 | TetrahedronVolume | 9113 | WKBGeoTetrahedronVolume（Tetrahedron=9114） |
| 6 | TriangularPrismVolume | 9124 | WKBGeoTriangularPrismVolume（TriangularPrism=9125） |
| 7 | TruncatedRegularGrid | 9120 | WKBGeoTruncatedRegularGrid（PlaneGrid=9121，Face=9122，Cell=9123） |
| 8 | RectifiedGrid | 无 | 无WKB载荷，仅params存参数（gml:RectifiedGrid为覆盖数据，不在WKB扩展范围） |

（2）编码约定：

1. WKB风格：每记录以byteOrder（1字节）+wkbType（uint32）起始；字节序按各记录byteOrder标志处理（允许混合）；坐标float64，索引/计数uint32。完整结构定义以标准§8.4.2为准。
2. PointZ钉定为完整OGC WKB PointZ：byteOrder+wkbType=1001+3个float64（29字节）。适用于WKBVertex.point、Pillar.headPos/tailPos、PlaneGrid.origin。
3. MultiTIN：标准未定义TIN集合类型码，以标准WKB GeometryCollection（wkbType=7）表示，numGeometries个成员均为WKBGeoTin。此为geo3dml_3d扩展的容器级约定。
4. CornerPointGrid：体元存8个Pillar位置（double[8]），非完整角点坐标；WKBGeoCornerPointGridCell含valid（bool，1字节）+zValue（byte，0=elevation，1=length）+positions（标准已修订增加zValue槽位）。Pillar按行优先（I-major）、体元按行-列-层顺序，与标准§8.3.4一致。
5. TriangularPrism：标准将顶/底面嵌为完整WKBTriangle记录；约定嵌入三角形的indexNo=0、neighborIndices全-1，vertexIndices分别取棱柱顶面/底面3个顶点索引；棱柱自身neighborIndices无邻接时填-1。
6. 邻接列表（NeighborList）无邻接时统一填-1（标准约定）。

（3）双写入路径：

| # | 路径 | 触发场景 | 行为 | 保真 |
|---|---|---|---|---|
| 1 | 字节拷贝 | 导入base64Binary模式XML，或自其它GeoPackage复制 | Base64解码后原样存储WKB字节流（或直接拷贝） | 位级无损：保留显式IndexNo、NeighborList、byteOrder |
| 2 | 合成 | 自SDK几何对象写出（文本模式XML导入或程序化构建） | 按标准结构生成WKB：IndexNo取顺序值，NeighborList填-1；CornerPointGrid须将SDK完整角点坐标投影到Pillar得到positions（按zValue取Z或距离） | 合规；邻接信息缺失（源数据本无）；CornerPointGrid为真实转码 |

（4）读取与权威性：BLOB为权威存储；解码为SDK几何对象是有损视图（SDK API无邻接存储、用位置索引，显式IndexNo/NeighborList被丢弃）。导出XML时，字节拷贝路径可将BLOB直接Base64编码还原原嵌入流；合成路径自SDK对象重新生成文本或base64。

（5）压缩：属容器级包装，非标准编码的一部分。compressed=1表示shape字节流经zlib压缩。标准WKB每记录含5字节头及IndexNo/邻接表，体积大于紧凑私有编码（TIN顶点38B、三角形33B、四面体41B）；CornerPointGrid体元反而更小（71B，存Pillar位置）。重复头部可压缩性高，默认启用zlib。

### 8.5 params（JSON，TEXT列）

| # | kind | params内容 |
|---|---|---|
| 1 | RectifiedGrid | {"origin":[x,y,z],"axisI":[x,y,z],"axisJ":[x,y,z],"axisK":[x,y,z],"low":[i,j,k],"high":[i,j,k]} |
| 2 | Annotation | {"labels":["标注1","标注2",...]}（与点序一一对应） |
| 3 | 其余 | NULL |

TruncatedRegularGrid的平面网格参数已含于WKB载荷（WKBGeoTruncatedRegularGridPlaneGrid），CornerPointGrid的zValue已含于WKB体元记录，均不再存params。RectifiedGrid的变换矩阵读取时由ComputeTransformMatrix重算，不存储。

### 8.6 可选二维预览几何

Writer选项（默认关闭）：为TIN等扩展几何在要素表geom列额外写入降级表示（如TIN→MULTIPOLYGON Z），供通用GIS预览。开启时g3d_shape仍为权威数据，读取端忽略预览几何。默认不启用，避免数据冗余与不一致。

## 9. 属性场（ShapeProperty）存储

### 9.1 表结构

```sql
CREATE TABLE g3d_property (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  target_shape_g3d_id TEXT NOT NULL REFERENCES g3d_shape(g3d_id),
  sampling_target TEXT NOT NULL
    CHECK (sampling_target IN ('Vertex','Edge','Face','Voxel')),
  version_no TEXT,
  version_timestamp TEXT
);

CREATE TABLE g3d_property_field (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_id INTEGER NOT NULL REFERENCES g3d_property(id) ON DELETE CASCADE,
  field_index INTEGER NOT NULL,
  name TEXT NOT NULL,
  label TEXT,
  value_type TEXT NOT NULL
    CHECK (value_type IN ('Text','Integer','Double','Boolean','Category','Object')),
  uom TEXT,
  definition TEXT,
  description TEXT,
  no_data_value TEXT,
  UNIQUE(property_id, field_index),
  UNIQUE(property_id, name)
);

CREATE TABLE g3d_property_values (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_id INTEGER NOT NULL REFERENCES g3d_property(id) ON DELETE CASCADE,
  field_index INTEGER NOT NULL,
  value_count INTEGER NOT NULL,
  encoding TEXT NOT NULL CHECK (encoding IN ('f64','i32','u8','text')),
  compressed INTEGER NOT NULL DEFAULT 0,
  chunked INTEGER NOT NULL DEFAULT 0,
  "values" BLOB,
  UNIQUE(property_id, field_index)
);

CREATE TABLE g3d_property_values_chunk (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_values_id INTEGER NOT NULL REFERENCES g3d_property_values(id) ON DELETE CASCADE,
  chunk_no INTEGER NOT NULL,
  data BLOB NOT NULL,
  UNIQUE(property_values_id, chunk_no)
);
```

### 9.2 设计要点

1. 一个几何对象可挂多个属性场（Vertex/Edge/Face/Voxel各一），target_shape_g3d_id指向g3d_shape.g3d_id（即Geometry的gml:id），与ShapeProperty.TargetShape语义一致。
2. 值采用列式存储：每字段一行。百万级体元的属性场不产生百万行记录。
3. 值数组整段存于BLOB；编码后（如启用压缩则为压缩后）BLOB超过阈值（默认32MB，Writer可配）时切分为固定大小块写入g3d_property_values_chunk，values置NULL、chunked=1；读取时按chunk_no升序拼接后再解压/解码。值数组随几何元素数线性增长，分块规避SQLite单BLOB默认1GB上限并支持分段读取。
4. 字段定义完整保留Field语义（含Uom、Definition、NoData），version_no/version_timestamp保留属性场版本信息。
5. NoData哨兵值按原值存入数组，不转NULL。

### 9.3 值数组编码（小端）

| # | value_type | encoding | 布局 |
|---|---|---|---|
| 1 | Double | f64 | float64[count] |
| 2 | Integer | i32 | int32[count] |
| 3 | Boolean | u8 | uint8[count]，0/1 |
| 4 | Text/Category | text | uint32 offsets[count+1] + UTF-8字节串；第i个值为字节区间[offsets[i], offsets[i+1])；空串为等值偏移 |

compressed=1时values列为上述字节流的zlib压缩结果。chunked=1时values列为NULL，字节流分块存于g3d_property_values_chunk，读取时按chunk_no升序拼接后再解压/解码（见9.2）。

### 9.4 一致性约束（读写层校验）

1. value_count必须等于目标几何对应采样目标的元素数（顶点数/边数/面片数/体元数）；边数由几何拓扑推算（TIN三角形边去重等），读取端校验失败即报错。
2. 同一属性场内各字段value_count一致。
3. RectifiedGrid体元数=(highI-lowI)*(highJ-lowJ)*(highK-lowK)；CornerPointGrid体元数=dimI*dimJ*dimK。
4. chunked=1时values须为NULL且分块行齐全（chunk_no自0连续）；chunked=0时values非NULL。

## 10. 要素关系存储

### 10.1 方案选择

不采用Related Tables Extension存储要素关系，原因：

1. Geo3DML关系可跨任意要素类（多张物理要素表），RTE映射表绑定单一表对，N个要素类将产生N²量级映射表；
2. 关系携带类型（7类地质关系）、名称、源/目标角色等语义，RTE映射表无标准槽位；
3. 通用RTE客户端无法理解地质语义，互操作收益为零。

采用自定义表，注册于geo3dml_3d扩展。RTE仅用于纹理媒体关联（见11.3）。

### 10.2 表结构

```sql
CREATE TABLE g3d_feature_relation (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  model_g3d_id TEXT NOT NULL REFERENCES g3d_model(g3d_id),
  ordinal INTEGER NOT NULL DEFAULT 0,
  relation_type TEXT NOT NULL CHECK (relation_type IN
    ('GeoFeatureRelation','GeologicalHistory','ContactRelation','IntrusiveRelation',
     'GeologicalStructure','AggregationRelation','BoundaryRelation')),
  name TEXT,
  source_feature_g3d_id TEXT NOT NULL,
  source_role TEXT,
  target_role TEXT
);

CREATE TABLE g3d_relation_target (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  relation_id INTEGER NOT NULL REFERENCES g3d_feature_relation(id) ON DELETE CASCADE,
  ordinal INTEGER NOT NULL,
  target_feature_g3d_id TEXT NOT NULL,
  UNIQUE(relation_id, ordinal)
);
```

relation_type取值与FeatureRelation::FeatureRelationTypeToName完全一致（GENERAL对应"GeoFeatureRelation"）。源/目标要素g3d_id不加外键约束（跨表），由读写层做存在性校验。

## 11. 可视化参数存储

### 11.1 样式（Style/StyleRule/Symbolizer/PBRMaterial）

策略：样式对象树整体序列化为Geo3DML XML片段存BLOB，复用g3dxml的Style读写实现，不拆解为关系表。理由：符号化器类型体系（Point/Line/Surface/GeoDiscreteCoverage、PBR材质、嵌套顶点/线框符号化器）结构复杂且演化中，XML片段保证无损与实现复用；样式不需要SQL级查询。

```sql
CREATE TABLE g3d_style (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  style_xml BLOB NOT NULL
);

CREATE TABLE g3d_layer_style (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  layer_g3d_id TEXT NOT NULL REFERENCES g3d_layer(g3d_id),
  style_g3d_id TEXT NOT NULL REFERENCES g3d_style(g3d_id),
  ordinal INTEGER NOT NULL,
  UNIQUE(layer_g3d_id, ordinal)
);
```

1. style_xml为Geo3DML `<Style>`元素片段（UTF-8），含FeatureTypeStyle、StyleRuleEqualTo、各类Symbolizer与PBRMaterial全部参数（baseColor、emissiveColor、metallic、roughness、specularColor、indexOfRefraction、纹理引用等）。
2. 片段中纹理ImageURI改写为内部URI：`gpkg-texture:<纹理g3d_id>`（见11.3）。
3. gpkg_data_columns登记style_xml的mime_type='application/xml'。
4. 读取端用g3dxml样式读取器解析片段重建Style对象；纹理URI按内部scheme从g3d_texture解析。

### 11.2 纹理（Texture/GBSymbol）

```sql
CREATE TABLE g3d_texture (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  g3d_id TEXT NOT NULL UNIQUE,
  name TEXT,
  data BLOB NOT NULL DEFAULT x'',
  content_type TEXT NOT NULL,
  width INTEGER,
  height INTEGER,
  wrap_mode TEXT,
  border_color TEXT,
  gb_code TEXT,
  gb_stroke_color TEXT,
  gb_fill_color TEXT,
  original_uri TEXT
);
```

| # | 纹理种类 | data | content_type | 其余列 |
|---|---|---|---|---|
| 1 | 图片纹理 | 图片字节 | image/png、image/jpeg等 | width/height、wrap_mode、border_color、original_uri |
| 2 | 国标图例符号纹理 | 空BLOB | application/x-gb-symbol | gb_code、gb_stroke_color、gb_fill_color、wrap_mode、border_color |

wrap_mode取值：Default、Repeat、MirrorRepeat、ClampToEdge、ClampToBorder（与Texture::WrapMode对应）。

写入流程：解析样式中ImageURI→相对路径以源XML文件目录为基准解析→读入图片字节→写入g3d_texture（无gml:id的纹理生成内部g3d_id）→样式片段中URI改写为gpkg-texture:<g3d_id>。图片内嵌后GeoPackage文件完全自包含，消除外挂图片依赖。

导出XML流程：将g3d_texture图片写出为输出XML同目录文件（文件名取original_uri basename或g3d_id），样式片段URI还原为original_uri（无原始URI时用生成的文件名），保证XML方案可继续消费。

### 11.3 RTE媒体关联

g3d_texture满足RTE媒体表定义（整型主键+data BLOB+content_type），按标准media关系类登记样式与纹理的关联，供GDAL等工具发现：

```sql
CREATE TABLE gpkgext_relations (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  base_table_name TEXT NOT NULL,
  base_primary_column TEXT NOT NULL DEFAULT 'id',
  related_table_name TEXT NOT NULL,
  related_primary_column TEXT NOT NULL DEFAULT 'id',
  relation_name TEXT NOT NULL,
  mapping_table_name TEXT NOT NULL UNIQUE
);

CREATE TABLE g3d_style_texture (
  base_id INTEGER NOT NULL REFERENCES g3d_style(id),
  related_id INTEGER NOT NULL REFERENCES g3d_texture(id),
  UNIQUE(base_id, related_id)
);
```

登记行：base_table_name='g3d_style'，related_table_name='g3d_texture'，relation_name='media'，mapping_table_name='g3d_style_texture'。g3d_style与g3d_texture同时登记gpkg_contents（data_type='attributes'）。映射行由样式片段中的纹理引用派生，是权威引用的索引化冗余。

### 11.4 场景样式与光源

```sql
CREATE TABLE g3d_scene_style (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  project_g3d_id TEXT NOT NULL UNIQUE REFERENCES g3d_project(g3d_id),
  background_color TEXT
);

CREATE TABLE g3d_light (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  project_g3d_id TEXT NOT NULL REFERENCES g3d_project(g3d_id),
  ordinal INTEGER NOT NULL,
  is_on INTEGER NOT NULL DEFAULT 1,
  light_type TEXT NOT NULL,
  pos_x DOUBLE, pos_y DOUBLE, pos_z DOUBLE,
  focal_x DOUBLE, focal_y DOUBLE, focal_z DOUBLE,
  intensity DOUBLE,
  ambient_color TEXT,
  diffuse_color TEXT,
  specular_color TEXT,
  UNIQUE(project_g3d_id, ordinal)
);
```

light_type取值与XML光源类型名一致：Head、Camera、Scene、DirectionalLight、PointLight、SpotLight。光源上限8个（与SceneStyle一致），写入端校验。

### 11.5 Actor不持久化

Actor是图层内要素的渲染绑定对象，由Layer::BuildActorsFromFeatures从要素与样式派生；g3dxml写出时亦将Actor合成按要素ID匹配的样式规则，而非独立持久化。本方案保持一致：Actor不建表，读取端重建。Actor的运行时可见性状态（IsVisible）不属于Geo3DML交换语义，不存储。

## 12. 空间索引

### 12.1 要素表二维索引（标准）

按gpkg_rtree_index扩展为每张要素表建立：

```sql
CREATE VIRTUAL TABLE rtree_<t>_geom USING rtree(id, minx, maxx, miny, maxy);
```

配套触发器按1.4 Annex F.3模板创建，gpkg_extensions登记scope=write-only。1.4触发器组为：

| # | 触发器 | 触发条件 | 动作 |
|---|---|---|---|
| 1 | rtree_<t>_<c>_insert | INSERT且新几何非空 | 插入索引记录 |
| 2 | rtree_<t>_<c>_update2 | UPDATE OF geom，主键不变，新几何为空/NULL | 删除索引记录 |
| 3 | rtree_<t>_<c>_update4 | UPDATE，主键变化，新几何为空/NULL | 删除新旧主键的索引记录 |
| 4 | rtree_<t>_<c>_update5 | UPDATE，主键变化，新几何非空 | 删旧插新（替代已弃用的update3） |
| 5 | rtree_<t>_<c>_update6 | UPDATE OF geom，主键不变，新旧几何均非空 | 更新索引记录（与update7共同替代已弃用的update1，兼容UPSERT） |
| 6 | rtree_<t>_<c>_update7 | UPDATE OF geom，主键不变，旧几何为空/NULL、新几何非空 | 插入索引记录 |
| 7 | rtree_<t>_<c>_delete | DELETE且旧几何非NULL | 删除索引记录 |

不得创建已弃用的update1、update3触发器。初始装载按1.4模板：INSERT OR REPLACE INTO rtree_<t>_<c> SELECT fid, ST_MinX(geom), ST_MaxX(geom), ST_MinY(geom), ST_MaxY(geom) FROM <t> WHERE geom NOT NULL AND NOT ST_IsEmpty(geom)。

实现注意：标准触发器模板依赖ST_MinX/ST_MaxX/ST_MinY/ST_MaxY/ST_IsEmpty等SQL函数。写入端须向SQLite注册这些函数（可基于GP头包络与空标志实现，无需完整解析WKB），或引入提供这些函数的GeoPackage SQLite扩展。本方案写入的几何均带XYZ包络，包络函数可直接读GP头实现。

精度注意：RTree以float32存储包络。对大数值坐标（如高斯投影8位东坐标），包络按坐标量级外扩一个安全余量（如max(1e-3, |坐标|*1e-6)），查询命中后以geom精确包络复核，避免漏检。

### 12.2 几何三维索引（自定义，可选）

SQLite RTree模块支持3-5维，为g3d_shape建立三维索引：

```sql
CREATE VIRTUAL TABLE rtree_g3d_shape_bbox USING rtree(id, minx, maxx, miny, maxy, minz, maxz);
```

注册于geo3dml_3d扩展（scope=write-only），触发器维护，float32同样外扩+精确复核（复核g3d_shape的double包络列）。Writer选项控制是否建立（默认建立）。

### 12.3 内容包络维护

gpkg_contents的min_x/min_y/max_x/max_y与last_change由标准Annex D触发器模板维护；g3d_feature_class与g3d_shape的包络列由写入端计算填充，更新要素时同步刷新。

## 13. 读写流程与API设计

### 13.1 Writer流程

1. 创建容器：设置application_id=0x47504B47、user_version=10400、encoding，建核心表与必备触发器，预置CRS行。
2. 注册扩展：按2.2清单写gpkg_extensions。
3. 坐标系：收集各模型CRS，按第4章规则注册srs_id与g3d_crs_source。
4. 工程：写g3d_project、工程元数据XML与引用、场景样式与光源。
5. 模型（按ordinal）：写g3d_model、模型元数据；逐要素类建物理要素表、登记contents/geometry_columns、写字段语义（gpkg_data_columns+g3d_field_meta）；逐要素写属性行、几何（核心→geom列；扩展→Geo3DML WKB编码，字节拷贝/合成双路径→g3d_shape）、属性场（大值数组分块）；写要素关系。
6. 地图与图层：写g3d_map/g3d_layer/g3d_feature_class绑定；样式序列化（纹理内嵌与URI改写）、g3d_layer_style、RTE登记。
7. 索引：建要素RTree与触发器、g3d_shape三维RTree；填充包络。
8. 校验：执行15.1合规与一致性检查；事务提交；可选VACUUM。

全流程单事务（失败回滚，不留半成品文件）；纹理图片读取失败按错误处理（不静默丢弃）。

### 13.2 Reader流程

1. 打开容器：校验application_id、必备表、geo3dml_3d扩展注册与g3d_info版本；不支持的版本报错。
2. 轻量枚举：读g3d_project/g3d_model/g3d_feature_class/g3d_map/g3d_layer，支持不加载几何的目录式浏览。
3. 按需加载：要素属性行→Feature对象；几何按kind分派（核心→GP二进制解码；扩展→标准WKB解码，按compressed解压）；经ObjectFactory创建几何实例（与g3dxml一致，支持g3dvtk工厂）。
4. 属性场懒加载：首次GetProperty时拼接分块（如chunked）、解压并解码值数组。
5. 样式：解析style_xml片段，纹理按gpkg-texture URI从g3d_texture供给；重建Map/Layer/Style后BindFeatureClassesToLayers。
6. 元数据：从gpkg_metadata XML片段重建ProjectMetadata/ModelMetadata。

### 13.3 API草案（g3dsqlite库）

```cpp
namespace g3dsqlite {
    /// GeoPackage写入选项。
    struct WriteOptions {
        bool compressBlobs = true;          ///< 几何与属性值BLOB启用zlib压缩
        int chunkThresholdMB = 32;          ///< 属性值BLOB分块阈值
        bool buildSpatialIndex = true;      ///< 建立RTree索引
        bool embedTextures = true;          ///< 内嵌纹理图片
        bool previewGeometry = false;       ///< 为TIN/MultiTIN写降级预览几何（MULTIPOLYGON Z）
        std::string sourceDirectory;        ///< 纹理相对路径解析基准
        g3dxml::SchemaVersion schemaVersion = g3dxml::Schema_2_x; ///< 源数据标准版本（元数据与样式序列化用）
    };

    /// GeoPackage写入器。
    class Writer {
    public:
        bool WriteProject(const geo3dml::Project& project, const std::string& filePath, const WriteOptions& options = {});
        bool WriteModel(const geo3dml::Model& model, const std::string& filePath, const WriteOptions& options = {});
        bool IsOK() const;
        std::string Error() const;
    };

    /// GeoPackage读取器。
    class Reader {
    public:
        explicit Reader(geo3dml::ObjectFactory* factory = nullptr);
        /// 读取工程或模型（与g3dxml::XMLReader.LoadXMLFile语义一致）。
        geo3dml::Object* LoadFile(const std::string& filePath);
        bool IsOK() const;
        std::string Error() const;
    };
}
```

接口风格对齐g3dxml（IsOK/Error、ObjectFactory注入、返回Object*由调用者dynamic_cast分派）。几何编解码独立为内部模块（Geo3DML WKB编解码器+Base64桥接），与表读写解耦；编码遵从Geo3DML标准§8.4.2，与XML base64Binary嵌入流同构。

### 13.4 依赖与构建

1. vcpkg引入sqlite3（必需）与zlib（压缩）；SQLiteCpp可选（或直接使用sqlite3 C API，减少依赖）。
2. 复活src/g3dsqlite构建目标，USE_G3DSQLITE_LIBRARIES选项保留；libG3DSqlite链接libGeo3DML，复用g3dxml的样式/元数据序列化能力（将所需读写函数提炼为可复用接口）。
3. 不引入GDAL运行时依赖；WKT库构建期内嵌。

## 14. 自定义开发内容清单

| # | 模块 | 内容 | 依赖 | 阶段 |
|---|---|---|---|---|
| 1 | 扩展规范文档 | geo3dml_3d扩展定义（表结构、容器约定：MultiTIN集合/压缩、URI scheme、版本策略；几何编码引用Geo3DML标准§8.4.2），供gpkg_extensions.definition引用与公开发布 | 本方案 | 1 |
| 2 | 容器管理 | 创建/打开/校验、PRAGMA（user_version=10400）、核心表与触发器、扩展注册、g3d_info | sqlite3 | 1 |
| 3 | CRS注册 | Geo3DML CRS解析、srs_id分配、内嵌WKT库、g3d_crs_source、复合CRS构造 | 模块2 | 2 |
| 4 | 元数据序列化 | 元数据XML片段生成/解析（对齐g3dxml）、gpkg_metadata登记、反范式列 | g3dxml | 2 |
| 5 | 要素表管理 | DDL生成、Field映射与f_前缀命名、字段语义登记、contents/geometry_columns登记 | 模块2 | 2 |
| 6 | 核心几何编解码 | GP头+WKB XYZ读写（4种核心类型+Annotation）、Requirement 152空几何编码（NaN空点） | 无 | 2 |
| 7 | Geo3DML WKB编解码 | 标准WKB扩展格式（9101–9125）读写、Base64桥接、字节拷贝/合成双路径、压缩 | zlib | 3 |
| 8 | 属性场编解码 | 列式值数组读写、大数组分块、元素数校验 | zlib | 3 |
| 9 | 层级与关系 | g3d_project/model/map/layer/feature_class、要素关系读写 | 模块5 | 3 |
| 10 | 样式与纹理 | 样式XML片段复用、纹理内嵌/URI改写/导出还原、RTE登记、场景样式与光源 | g3dxml | 3 |
| 11 | 空间索引 | 要素RTree+1.4触发器组（update5/6/7）、ST_*函数注册、三维RTree、包络维护与精度外扩 | 模块5/7 | 3 |
| 12 | Reader集成 | 懒加载、ObjectFactory分派、BindFeatureClassesToLayers | 全部 | 3 |
| 13 | 验证与工具 | 合规校验器、往返测试、example-1转换样例、XML↔GeoPackage互转命令行 | 全部 | 4 |

阶段划分与可行性评估一致：阶段1规范设计（约1周），阶段2合规基座（约2周），阶段3三维扩展（约2-3周），阶段4验证工具（约1-2周）。

阶段1产出：doc/geo3dml-3d-extension.md（geo3dml_3d扩展规范，随仓库发布，已在doc/.gitignore加白名单），内容覆盖模块1要求的表结构、容器约定（MultiTIN集合/压缩、gpkg-texture URI scheme、版本策略），几何编码引用Geo3DML标准§8.4.2。模块2产出：src/g3dsqlite容器管理实现（SQLiteConnection连接/语句/事务封装、Container创建/打开/校验、扩展注册、g3d_info）与单元测试G3DSqliteUnitTest；sqlite3依赖经vcpkg引入（启用rtree特性）。

阶段2产出（模块3-6，均位于src/g3dsqlite，单元测试并入G3DSqliteUnitTest）：

| # | 模块 | 实现 | 说明 |
|---|---|---|---|
| 1 | CRS注册 | CRSRegistry、BuiltinCRSData（generate_builtin_crs.py自PROJ数据库生成） | 内置WKT1/WKT2对照库覆盖EPSG:4326/4979、CGCS2000系列（含6度/3度高斯-克吕格）、北京54/西安80高斯-克吕格、WGS84 UTM全带及常用垂直CRS；支持EPSG引用解析、权威名+Parameter组合、名称/中文别名匹配、局部工程CRS（LOCAL_CS/ENGCRS）、复合CRS（COMPD_CS/COMPOUNDCRS）、显式WKT注入与原始字符串冲突校验 |
| 2 | 元数据序列化 | MetadataStore；g3dxml新增XMLMetadataIO（自XMLWriter/XMLModelReader/XMLProjectReader提炼） | 元数据XML片段生成/解析与g3dxml元素结构一致；gpkg_metadata/gpkg_metadata_reference登记；g3d_project/g3d_model反范式列值提取（列写入随模块9） |
| 3 | 要素表管理 | FeatureTableManager | DDL生成（f_前缀、引号标识符、重名校验）、gpkg_data_columns/g3d_field_meta字段语义登记、contents/geometry_columns登记、要素行写入（NoData原值、跨表ID唯一性校验）、字段定义读回 |
| 4 | 核心几何编解码 | CoreGeometryCodec | GP头+WKB XYZ编解码（Point/LineString/MultiPoint/MultiLineString/Annotation），Requirement 152空几何编码，GP头包络读取（供ST_*函数），大端WKB载荷兼容读取 |

阶段3产出（模块7-12）：

| # | 模块 | 实现 | 说明 |
|---|---|---|---|
| 1 | Geo3DML WKB编解码 | Geo3DMLWKBCodec、Base64、BlobCompression、ShapeStore、Json/ShapeParams | 标准WKB（9101-9125）合成/解码、MultiTIN集合约定、字节拷贝路径、zlib压缩、g3d_shape注册读写、Annotation/RectifiedGrid params |
| 2 | 属性场编解码 | PropertyStore、PropertyValueCodec、GeometryElementCount | 列式值数组（f64/i32/u8/text）、大数组分块（g3d_property_values_chunk）、value_count与几何元素数校验（TIN边去重、体元/角点网格/规则网格公式） |
| 3 | 层级与关系 | HierarchyStore | 工程/模型/地图/图层/要素类登记与读回、反范式列写入、要素关系跨表存在性校验（关系在所有要素写入后统一写入，支持跨模型引用） |
| 4 | 样式与纹理 | g3dxml::XMLStyleIO、StyleStore | 样式XML片段复用g3dxml读写、纹理内嵌与gpkg-texture URI改写、RTE media登记、场景样式与光源、纹理导出还原 |
| 5 | 空间索引 | SpatialIndexBuilder | ST_MinX/ST_MaxX/ST_MinY/ST_MaxY/ST_IsEmpty函数（包络外扩）、要素RTree 1.4触发器组、g3d_shape三维RTree、contents的last_change维护触发器 |
| 6 | Reader/Writer集成 | include/g3dsqlite/Writer.h、Reader.h、LazyShapeProperty | 单事务写入（失败回滚删文件）、属性场懒加载、BindFeatureClassesToLayers重建绑定、data/example-1 XML→GeoPackage→对象语义往返测试接入CTest |

阶段3同步修复的g3dxml缺陷：XMLFeatureReader对自闭合空值元素（如`<swe:Text />`）读取越界导致后续要素被静默丢弃，已修复并由example-1往返测试覆盖。

阶段4产出（模块13）：

| # | 项 | 实现 | 说明 |
|---|---|---|---|
| 1 | 合规校验器 | Validator（src/g3dsqlite） | 15.1清单全部10项检查，收集全部问题不短路；含要素表登记、扩展完整性、跨表引用与ID唯一性、value_count一致性、几何BLOB自洽与Requirement 152、1.4触发器组与包络覆盖、RTE一致性 |
| 2 | XML↔GeoPackage互转命令行 | g3dconvert（src/tool，选项Build_Geo3DML_CPP_Tools） | xml2gpkg（标准版本探测/选项、压缩/索引/纹理/预览开关）、gpkg2xml（纹理导出与URI还原、标准版本取自g3d_info）、validate三个子命令 |
| 3 | 导出模块 | XMLExport（src/g3dsqlite） | GeoPackage→Geo3DML XML：内嵌纹理导出为XML同目录文件，gpkg-texture URI还原为导出文件名 |
| 4 | 往返测试与样例 | test_validator.cpp、test_writer_reader.cpp扩展、data/example-1.gpkg | XML→GeoPackage→对象、GeoPackage→XML→对象双向往返（含example-1真实数据与纹理）；example-1转换样例（--schema-version 2.0，源数据为v1/v2混合命名空间） |

## 15. 校验、测试与往返保真

### 15.1 容器合规校验清单

| # | 检查项 |
|---|---|
| 1 | application_id=0x47504B47，user_version=10400 |
| 2 | 必备表存在且结构符合标准；gpkg_spatial_ref_sys必备行齐全 |
| 3 | 每张要素表在gpkg_contents有features行，在gpkg_geometry_columns有合法声明 |
| 4 | gpkg_extensions注册完整（标准扩展+geo3dml_3d），definition/scope合法 |
| 5 | 外键完整性（PRAGMA foreign_key_check）；g3d_id跨表引用存在性；对象ID包内按类型唯一、要素ID跨全部要素表唯一 |
| 6 | 属性场value_count与几何元素数一致；采样目标合法；分块行与chunked标志自洽 |
| 7 | 几何BLOB的wkbType/计数自洽；索引包络覆盖实际几何 |
| 8 | RTE登记与映射行一致；g3d_style/g3d_texture已登记contents |
| 9 | RTree触发器为1.4版本：update5/update6/update7齐全，无弃用的update1/update3 |
| 10 | 空几何编码符合Requirement 152（空标志、无包络、空Point为NaN坐标） |

### 15.2 往返保真规则

1. 对象ID：全部gml:id字符串（g3d_id）逐字保留，不做大小写或格式规范化。
2. 坐标与数值：double二进制存储，位级一致（优于XML文本精度）。
3. 顺序：ordinal列保证模型、要素类、要素（fid序）、图层、样式、关系目标、光源顺序。
4. 属性值：NoData哨兵原值保留；NULL与哨兵语义区分。
5. 元数据：XML片段逐字保留（权威存储）。
6. 样式：经g3dxml片段往返，语义一致；纹理URI改写可逆（original_uri保留）。
7. base64模式XML↔GeoPackage：BLOB与Base64解码字节流位级一致（字节拷贝路径），以字节相等断言测试。
8. 测试基准：data/example-1（8个XML文件）→单个GeoPackage→导出XML→与原始数据语义比对（ID、几何、属性、样式、关系）；接入CTest。另构造覆盖全部11种几何类型、四类采样目标、7种关系类型的合成测试数据，以及base64模式XML的字节相等测试。

### 15.3 与现有缺陷修复的关系

代码评审揭示的读写不对称问题（Boolean属性丢失、纹理条件写反等）已在近期提交修复；本存储层复用g3dxml序列化路径，须以15.2往返测试作为验收门槛，防止缺陷经复用路径传入。

## 16. 风险与限制

| # | 风险/限制 | 应对 |
|---|---|---|
| 1 | 通用GIS软件仅能读写标准合规部分，三维几何/属性场需本SDK或OpenGeo3D解析 | 明确产品边界；可选预览几何（8.6）改善浏览体验 |
| 2 | RTree float32精度导致大坐标索引误差 | 包络外扩+double精确复核 |
| 3 | SQLite单BLOB默认上限约1GB | 几何整段存储（数据量远小于上限）；属性值大数组分块存储；zlib压缩减小体积 |
| 4 | 单写者并发模型 | WAL多读单写；建模软件场景适配 |
| 5 | 几何编码已遵从Geo3DML标准WKB；OGC未来若采纳官方GeoPackage三维扩展，仍需容器级迁移 | 编解码独立模块；编码与XML Base64同构，迁移成本低 |
| 6 | 样式往返依赖g3dxml序列化质量 | 往返测试覆盖；缺陷修复同步 |
| 7 | 自定义CRS的WKT表达不完整（局部坐标系语义损失） | g3d_crs_source无损保留原始字符串；WKT仅作互操作近似 |
| 8 | 扩展definition URI需公开发布才具备完整互操作意义 | 阶段1产出规范文档并随仓库发布 |
| 9 | 旧版客户端对1.4的识别：GDAL 3.7.1起支持1.4（3.11起默认），更旧的GDAL/QGIS及移动端GeoPackage库可能不识别user_version=10400 | 核心表结构与1.2读取器向后兼容（差异仅在触发器名与空几何编码）；如须兼容极旧客户端，可预留降级写出选项（后续可选） |
| 10 | 标准WKB逐记录头与邻接表带来体积开销 | zlib压缩（重复头部可压缩性高） |

## 附录A：自定义表DDL汇总

见第4-11章各表定义。g3d_info补充定义：

```sql
CREATE TABLE g3d_info (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  extension_version TEXT NOT NULL,
  geo3dml_schema_version TEXT,
  writer_name TEXT,
  writer_version TEXT,
  created_utc TEXT
);
```

extension_version当前为"1.0"；geo3dml_schema_version记录源数据标准版本（"1.0"/"2.0"等）。

## 附录B：几何编码示例

TIN（3顶点1三角形）WKBGeoTin字节流（小端，未压缩）：

```
01                byteOrder=1（小端）
0F 23 00 00       wkbType=9111（WKBGeoTin）
03 00 00 00       numVertices=3
  [WKBVertex ×3]  每个：01 + 95 23 00 00（9101）+ indexNo（u32）
                  + PointZ（01 + E9 03 00 00（1001）+ 3个float64）
01 00 00 00       numTriangles=1
  [WKBTriangle ×1] 01 + 98 23 00 00（9112）+ indexNo（u32）
                  + vertexIndices（u32[3]，如00 00 00 00 01 00 00 00 02 00 00 00）
                  + neighborIndices（u32[3]，无邻接填FF FF FF FF）
```

Point（核心类型）GP二进制：magic "GP"、version=0、flags=0x0A（XYZ包络+小端）、srs_id、48字节包络、WKB PointZ（类型码1001+3个float64）。

空Point（Requirement 152）GP二进制：magic "GP"、version=0、flags=0x18（空标志+小端+包络指示0）、srs_id、无包络、WKB PointZ载荷的3个坐标均为quiet NaN（小端00 00 00 00 00 00 f8 7f）。
