# geo3dml_3d GeoPackage扩展规范

版本：v1.0.12
日期：2026-12-13
扩展版本：1.0（记录于g3d_info.extension_version）

## 1. 扩展概述

### 1.1 扩展定义

| # | 项 | 内容 |
|---|---|---|
| 1 | 扩展名（extension_name） | geo3dml_3d |
| 2 | 作者 | Geo3DML-CPP项目 |
| 3 | definition URI | [https://github.com/WuZixing/Geo3DML-CPP](https://github.com/WuZixing/Geo3DML-CPP/blob/master/doc/geopackage-geo3dml-3d-extension.md) （本规范文档随仓库发布于 doc/geopackage-geo3dml-3d-extension.md，正式发布后再使用永久definition地址。） |
| 4 | scope | read-write（空间索引类表为write-only） |
| 5 | 扩展版本 | 1.0，记录于g3d_info表，独立于GeoPackage容器版本 |

### 1.2 目的与范围

本扩展定义以GeoPackage为容器存储Geo3DML三维地质模型的表结构与容器级约定，适用数据范围为Geo3DML v1.0（中国地质调查局标准，XML命名空间 http://www.cgs.gov.cn/geo3dml ）与v2.x（中国地理信息协会标准）定义的全部对象：工程-模型-地图-图层层级、要素与要素属性、几何对象（含TIN与六类体几何）、属性场、要素关系、可视化参数（样式、纹理、场景样式与光源）。

总体策略为"核心标准合规 + 注册自定义扩展"：

1. 属性数据、2D/2.5D几何、字段语义、元数据、坐标参照系、纹理媒体关联，按GeoPackage核心标准与已采纳扩展存储，保证QGIS/GDAL等通用工具可读写这部分内容。
2. 三维几何（TIN及六类体几何）、属性场、要素关系、工程层级、样式等核心标准无法表达的内容，以本扩展的注册表存储。扩展几何采用Geo3DML标准自身定义的WKB扩展编码（Geo3DML标准§8.4.2），本扩展仅定义容器级约定，不额外定义私有几何编码。
3. 一个GeoPackage文件对应一个Geo3DML工程（Project）或一个独立模型（Model）。

### 1.3 关键标准约束

| # | 约束 | 对本扩展的影响 |
|---|---|---|
| 1 | GeoPackage核心几何类型仅8种线性类型，Annex F.1非线性几何扩展有7中类型，但均不含Geo3DML使用的TIN、POLYHEDRALSURFACE等几何数据。同时，Annex F.2用户自定义几何类型的GeoPackageBinary编码扩展已于2016年被移除。 | 本扩展需要定义存储TIN与体几何的机制。本扩展使用专门的g3d_shape表存储这些几何数据，一方面便于统一建立三维空间索引，一方面也便于记录属性场与几何对象的关联关系（属性场不是关联至要素）。而GeoPackage定义的要素表中的几何数据列则可选择性的用于存储上述几何对象的平面投影数据（如用于预览等）。 |
| 2 | attributes表必须具有INTEGER PRIMARY KEY AUTOINCREMENT列（Requirement 119）。 | 本扩展全部数据表统一使用 id INTEGER PRIMARY KEY AUTOINCREMENT。 |
| 3 | RTree空间索引扩展仅二维，RTree坐标为32位浮点。 | 三维索引以本扩展自定义；索引包络须外扩并精确复核。 |
| 4 | gpkg_geometry_columns的z/m列取值：0禁止、1必须、2可选。 | 带Z的核心几何声明z=2、m=0。 |
| 5 | F.4几何类型触发器、F.5几何SRS触发器扩展已弃用。 | 几何类型/SRS一致性由读写层校验，不建这两类触发器。 |
| 6 | Related Tables Extension的relation_name限media、simple_attributes、features、attributes、tiles或 x-<author>_<name> 形式。 | 纹理用标准media类；地质要素关系语义超出RTE表达能力，用本扩展自定义表。 |
| 7 | GeoPackage 1.4重构RTree索引触发器：update1、update3弃用，由update5与update6+update7取代。 | 必须创建1.4触发器组，不得创建弃用触发器。 |
| 8 | Requirement 152：空几何须置空标志、包络指示为0，空Point以IEEE-754 quiet NaN坐标编码。 | 核心几何编码器按此实现。 |

## 2. 规范性引用

| # | 文档 | 说明 |
|---|---|---|
| 1 | OGC 12-128r19，GeoPackage Encoding Standard 1.4.0（https://docs.ogc.org/is/12-128r19/12-128r19.html） | 容器、要素表、attributes表、扩展机制、Annex F注册扩展 |
| 2 | OGC 18-000，GeoPackage Related Tables Extension 1.0（https://docs.ogc.org/is/18-000/18-000.html） | 表间关系与媒体关联（1.3起并入主标准Annex F.12） |
| 3 | GeoPackage Metadata / Schema / CRS WKT 扩展（12-128r19 Annex F.8/F.9/F.10） | 元数据、字段语义、WKT2坐标参照系 |
| 4 | OGC 18-010r7，CRS WKT2:2019 | definition_12_063列在需要时使用的WKT语法 |
| 5 | Geo3DML v1.0 / v2.x 标准，§8.4.2"扩展的几何数据的WKB格式"（表18） | 数据模型、XML编码语义与扩展几何二进制编码 |
| 6 | ISO 13249-3（SQL/MM）WKB编码 | 核心几何的二进制载荷 |
| 7 | RFC 1950（zlib） | BLOB压缩格式 |

## 3. 容器要求

### 3.1 容器约定

| # | 项 | 取值 |
|---|---|---|
| 1 | PRAGMA application_id | 0x47504B47（"GPKG"） |
| 2 | PRAGMA user_version | 10400（GeoPackage 1.4.0，五位数编码：主版本×10000+次版本×100+修订号） |
| 3 | 编码 | UTF-8（SQLite默认） |
| 4 | PRAGMA foreign_keys | ON（读写会话均开启） |
| 5 | 日志模式 | 写入期DELETE或WAL；交付文件建议VACUUM后DELETE模式。 |
| 6 | 文件扩展名 | .gpkg |
| 7 | 媒体类型 | application/geopackage+sqlite3 |

### 3.2 核心表与必备行

容器须具备GeoPackage 1.4核心表：gpkg_spatial_ref_sys、gpkg_contents、gpkg_geometry_columns、gpkg_extensions。gpkg_spatial_ref_sys预置必备行：srs_id=-1（undefined Cartesian，organization NONE）、0（undefined geographic）、4326（WGS84）。

### 3.3 须注册的已采纳扩展

使用本扩展的GeoPackage文件须同时按GeoPackage扩展机制注册以下已采纳扩展：

| # | 扩展名 | 用途 |
|---|---|---|
| 1 | gpkg_metadata | 工程/模型元数据（XML片段权威存储） |
| 2 | gpkg_schema | 字段标题/描述/约束（gpkg_data_columns等） |
| 3 | gpkg_crs_wkt | definition_12_063列（WKT2坐标参照系） |
| 4 | gpkg_rtree_index | 要素表二维空间索引 |
| 5 | related_tables | 样式-纹理媒体关联 |

不采纳CRS WKT 1.1扩展（gpkg_crs_wkt_1_1）及其epoch列：地质模型使用静态或局部坐标系，无动态CRS坐标历元需求。

## 4. gpkg_extensions注册清单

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

definition列取值：标准扩展用各自规范URL，优先使用1.4版永久链接（如 http://www.geopackage.org/spec140/#extension_metadata ）；geo3dml_3d用1.1节URI。

## 5. 命名与标识约定

### 5.1 表与列命名

1. 自定义表一律以 `g3d_` 为前缀；RTree索引表按标准模板 `rtree_<表名>_<列名>`。
2. 要素表名：`fc_<净化后的要素类名>_<g3d_feature_class.id>`（末段为要素类注册行的整型主键）。净化规则：仅保留 [A-Za-z0-9_]，其余字符替换为 `_`；总长截断至64字符。物理表名与Geo3DML要素类的对应关系记录于 g3d_feature_class.table_name。
3. 要素表保留列：`fid`、`g3d_id`、`g3d_name`、`geom`。属性列一律命名为 `f_<Field.Name>`：不检查与保留列的冲突、不检查标识符合法性、不做净化，全部字段列统一加前缀 `f_`（结构上即避免与保留列冲突）；Field.Name原样保留，DDL中以引号标识符（双引号）书写以容纳任意字符。原始字段名记录于gpkg_data_columns.name。若两个字段名在SQLite标识符比较下重名（ASCII不区分大小写），CREATE TABLE执行失败并报错。

### 5.2 对象标识

Geo3DML对象继承gml:AbstractGMLType（GML 3.2.1），其gml:id为xs:ID类型（NCName），标准不要求UUID。因此：

1. 各对象表以 `g3d_id TEXT NOT NULL UNIQUE` 列存储gml:id原始字符串，逐字保留、区分大小写，不做任何规范化（不转小写、不补前缀、不校验格式）；存储层将ID视为不透明字符串，NCName格式合法性属XML层问题。
2. 跨表引用列命名为 `<对象>_g3d_id`（如project_g3d_id、model_g3d_id、target_shape_g3d_id），值为目标对象的g3d_id；整型 id/fid 仅作容器内主键与行级元数据引用。
3. 唯一性范围：xs:ID在XML文档内唯一。一个GeoPackage对应一个工程文档，对象ID须包内按类型唯一；要素ID须跨全部要素表唯一（SQLite无法跨表约束，由写入端校验）。导入多个来源文件发生ID冲突时报错，不静默改写。
4. g3d_texture在Geo3DML中无对应gml:id，其g3d_id为内部生成的标识符，仅用于容器内引用与纹理URI。

### 5.3 颜色与顺序

1. 颜色：TEXT，格式 `#RRGGBBAA`（8位分量十六进制，与Geo3DML SDK的Color内部表示一致，无损）。
2. 顺序：凡Geo3DML中有序的集合（模型、要素类、图层、样式、关系目标、光源等）以 `ordinal` 列（从0开始）保持顺序。

## 6. 表定义

### 6.1 表清单

| # | 表名 | 类别 | 用途 | 登记gpkg_contents |
|---|---|---|---|---|
| 1 | g3d_info | 自定义 | 扩展版本与容器级信息 | 否 |
| 2 | g3d_crs_source | 自定义 | Geo3DML原始CRS信息 | 否 |
| 3 | g3d_project | 自定义 | 工程 | 否 |
| 4 | g3d_model | 自定义 | 模型 | 是，attributes |
| 5 | g3d_feature_class | 自定义 | 要素类注册与三维外包盒 | 否 |
| 6 | g3d_map | 自定义 | 三维地质图 | 否 |
| 7 | g3d_layer | 自定义 | 图层 | 否 |
| 8 | fc_*（每要素类一张） | 核心要素表 | 要素属性与核心几何 | 是，features |
| 9 | g3d_field_meta | 自定义 | 字段扩展语义（Uom/NoData等） | 否 |
| 10 | g3d_shape | 自定义 | 几何注册与扩展几何BLOB | 否 |
| 11 | g3d_property | 自定义 | 属性场 | 否 |
| 12 | g3d_property_field | 自定义 | 属性场字段定义 | 否 |
| 13 | g3d_property_values | 自定义 | 属性场值（列式BLOB） | 否 |
| 14 | g3d_property_values_chunk | 自定义 | 大属性值数组BLOB分块 | 否 |
| 15 | g3d_feature_relation | 自定义 | 要素关系 | 否 |
| 16 | g3d_relation_target | 自定义 | 关系目标要素 | 否 |
| 17 | g3d_style | 自定义 | 样式（XML片段BLOB） | 是，attributes |
| 18 | g3d_layer_style | 自定义 | 图层-样式绑定 | 否 |
| 19 | g3d_texture | 自定义（RTE媒体表） | 纹理图像与图例符号 | 是，attributes |
| 20 | g3d_style_texture | RTE映射表 | 样式-纹理关联 | 否 |
| 21 | g3d_scene_style | 自定义 | 场景样式 | 否 |
| 22 | g3d_light | 自定义 | 光源 | 否 |
| 23 | rtree_<要素表>_geom | 标准索引 | 要素二维空间索引 | 否 |
| 24 | rtree_g3d_shape_bbox | 自定义索引 | 几何三维空间索引 | 否 |

g3d_style与g3d_texture因参与RTE关系，按RTE Requirement 5/6必须登记gpkg_contents（data_type='attributes'）；g3d_model因模型元数据对其做row级引用，按Metadata扩展Requirement 97必须登记gpkg_contents（data_type='attributes'）；其余g3d_*表属扩展内部表，不登记，避免在GIS软件图层列表中产生噪声。

### 6.2 关联关系概要

```
g3d_project 1─N g3d_model 1─N g3d_feature_class 1─1 fc_*（物理要素表）
g3d_project 1─N g3d_map   1─N g3d_layer N─1 g3d_feature_class
g3d_layer   1─N g3d_layer_style N─1 g3d_style 1─N g3d_style_texture N─1 g3d_texture
fc_*行      1─1 g3d_shape（几何注册） 1─N g3d_property 1─N g3d_property_values
g3d_model   1─N g3d_feature_relation 1─N g3d_relation_target
g3d_project 1─1 g3d_scene_style 1─N g3d_light
gpkg_metadata ← gpkg_metadata_reference（geopackage级→工程；row级→g3d_model行）
```

### 6.3 g3d_info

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

### 6.4 g3d_crs_source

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

无损保留Geo3DML元数据中的原始CRS字符串（CoordRefSysID、CoordRefSysParam、VerticalRefSysCategory、VerticalRefSysValue）。CRS映射规则见第9章。

### 6.5 工程-模型-地图-图层层级

约定：

1. 一个文件至多一个工程（g3d_project至多一行）；独立模型包允许g3d_project为空，模型的project_g3d_id为NULL。
2. 层级引用用g3d_id；物理要素表通过g3d_feature_class.table_name关联。
3. Map/Layer不复制要素数据，仅通过feature_class_g3d_id绑定要素类（与Geo3DML的Layer绑定语义一致），读取后重建指针绑定。
4. Actor为派生运行时对象，不持久化（见11.5）。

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

说明：

1. model_type取值与Geo3DML SDK的Model::ModelTypeToName一致。
2. g3d_feature_class外包盒六列存储三维范围（gpkg_contents仅二维）；空要素类六列为NULL。
3. g3d_project/g3d_model的元数据反范式列每次写入时从元数据对象重新生成；读取时以gpkg_metadata中的XML为准重建元数据对象，反范式列仅供SQL查询与外部工具浏览（见第10章）。

### 6.6 要素表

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
| 2 | g3d_id | Feature.GetID() | Geo3DML要素ID（gml:id原始字符串），跨表引用键。 |
| 3 | g3d_name | Feature.GetName() | 要素名称 |
| 4 | geom | Feature.GetGeometry() | 核心类型几何的Standard GeoPackage Binary；扩展类型几何此处为NULL，真实数据存g3d_shape（见第7章）。 |
| 5 | 属性列 | 要素字段值 | 每Field一列，列名f_<Field.Name>（见5.1）。 |

Field到列的映射：

| # | Field.ValueType | SQLite列类型 | 值存储 | 备注 |
|---|---|---|---|---|
| 1 | Text | TEXT | UTF-8字符串 | |
| 2 | Category | TEXT | 类别名字符串 | 预定义类别集合已知时可选建enum约束 |
| 3 | Integer | INTEGER | 32位整数 | |
| 4 | Double | REAL | 64位浮点 | 无损 |
| 5 | Boolean | INTEGER | 0/1 | |
| 6 | Object | TEXT | 序列化文本 | Geo3DML对象值无关系型对应；写入时序列化，读取时还原；无法序列化的值报错 |

值语义约定：

1. NULL表示要素未提供该字段值。
2. NoData哨兵值按原值存储（不转为NULL），哨兵定义记录于g3d_field_meta.no_data_value，与Geo3DML语义一致，保证往返无损。
3. 字段定义（Field对象）不随要素行存储，统一登记于gpkg_data_columns与g3d_field_meta。

内容登记与几何列声明：

1. gpkg_contents：data_type='features'，identifier=要素类g3d_id，description=要素类名，min_x/min_y/max_x/max_y=要素类二维外包盒，srs_id=模型CRS，last_change由触发器维护。
2. gpkg_geometry_columns：column_name='geom'，z=2，m=0；geometry_type_name按要素类内几何类型确定：

| # | 要素类几何构成 | geometry_type_name |
|---|---|---|
| 1 | 全部为同一核心类型 | 该类型名（POINT/LINESTRING/MULTIPOINT/MULTILINESTRING） |
| 2 | 多种核心类型混合 | GEOMETRY |
| 3 | 含扩展类型（TIN/体几何） | GEOMETRY（扩展类型几何在geom列为NULL，实体见g3d_shape） |

3. 要素ID属性：Geo3DML样式规则中字段名"gml:id"在读取端映射到g3d_id列参与规则匹配；写出端还原为"gml:id"。

### 6.7 g3d_field_meta

Schema扩展（gpkg_data_columns）登记：table_name/column_name=物理表名/列名，name=Field.Name（原始字段名），title=Field.Label，description=Field.Description，mime_type=NULL（非BLOB列），constraint_name可选指向gpkg_data_column_constraints。

Schema扩展没有值类型、Uom、Definition、NoData等槽位，以自定义表补充。Field.Name/Label/Description以gpkg_data_columns.name/title/description为权威，本表不重复存储，两表按(table_name, column_name)关联：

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

### 6.8 g3d_shape

所有几何对象（含核心类型）均在g3d_shape登记一行，作为几何注册表：统一承载几何对象ID（g3d_id，即属性场的TargetShape引用键）、类型、外包盒、参数。核心类型行shape为NULL，读取时从要素表geom列取几何。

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
  min_x DOUBLE, min_y DOUBLE, min_z DOUBLE,
  max_x DOUBLE, max_y DOUBLE, max_z DOUBLE,
  UNIQUE(feature_table, feature_fid)
);
```

kind取值：Point、LineString、MultiPoint、MultiLineString、Annotation、TIN、MultiTIN、CornerPointGrid、CuboidVolume、TetrahedronVolume、TriangularPrismVolume、TruncatedRegularGrid、RectifiedGrid（与Geo3DML SDK ObjectFactory几何类型名一致）。

shape列存储Geo3DML标准WKB扩展格式字节流（见第7章），整段存于单一BLOB，不分块，一律经zlib压缩，读取时先解压再按WKB解析。核心类型行shape为NULL。

### 6.9 属性场表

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
  property_field_id INTEGER NOT NULL UNIQUE REFERENCES g3d_property_field(id) ON DELETE CASCADE,
  value_count INTEGER NOT NULL,
  encoding TEXT NOT NULL CHECK (encoding IN ('f64','i32','u8','text')),
  chunked INTEGER NOT NULL DEFAULT 0,
  "values" BLOB
);

CREATE TABLE g3d_property_values_chunk (
  id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL,
  property_values_id INTEGER NOT NULL REFERENCES g3d_property_values(id) ON DELETE CASCADE,
  chunk_no INTEGER NOT NULL,
  data BLOB NOT NULL,
  UNIQUE(property_values_id, chunk_no)
);
```

设计要点：

1. 一个几何对象可挂多个属性场（Vertex/Edge/Face/Voxel各一），target_shape_g3d_id指向g3d_shape.g3d_id（即Geometry的gml:id），与ShapeProperty.TargetShape语义一致。
2. 值采用列式存储：每字段一行。百万级体元的属性场不产生百万行记录。
3. 值数组整段存于BLOB；zlib压缩后BLOB超过阈值（默认32MB，写入端可配）时切分为固定大小块写入g3d_property_values_chunk，values置NULL、chunked=1；读取时按chunk_no升序拼接后再解压/解码。值数组随几何元素数线性增长，分块规避SQLite单BLOB默认1GB上限并支持分段读取。
4. 字段定义完整保留Field语义（含Uom、Definition、NoData），version_no/version_timestamp保留属性场版本信息。
5. NoData哨兵值按原值存入数组，不转NULL。

值数组编码与一致性约束见第8章。

### 6.10 要素关系表

要素关系不采用Related Tables Extension存储（关系可跨任意要素类、携带地质类型与角色语义，超出RTE表达能力），采用自定义表：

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

relation_type取值与Geo3DML SDK的FeatureRelation::FeatureRelationTypeToName完全一致（GENERAL对应"GeoFeatureRelation"）。源/目标要素g3d_id不加外键约束（跨表），由读写层做存在性校验。

### 6.11 样式与纹理表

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

纹理种类：

| # | 纹理种类 | data | content_type | 其余列 |
|---|---|---|---|---|
| 1 | 图片纹理 | 图片字节 | image/png、image/jpeg等 | width/height、wrap_mode、border_color、original_uri |
| 2 | 国标图例符号纹理 | 空BLOB | application/x-gb-symbol | gb_code、gb_stroke_color、gb_fill_color、wrap_mode、border_color |

wrap_mode取值：Default、Repeat、MirrorRepeat、ClampToEdge、ClampToBorder（与Geo3DML SDK的Texture::WrapMode对应）。

样式与纹理的序列化、URI改写及RTE媒体关联见第11章。

### 6.12 场景样式与光源表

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

light_type取值与Geo3DML XML光源类型名一致：Head、Camera、Scene、DirectionalLight、PointLight、SpotLight。光源上限8个（与Geo3DML的SceneStyle一致），写入端校验。

## 7. 几何存储约定

### 7.1 双轨策略

| # | 几何类型 | 存储位置 | 编码 |
|---|---|---|---|
| 1 | Point、LineString、MultiPoint、MultiLineString | 要素表geom列 | Standard GeoPackage Binary（GP头+WKB XYZ） |
| 2 | Annotation | 要素表geom列（MULTIPOINT Z）+ g3d_shape.params（标注文本） | 同上 |
| 3 | TIN、MultiTIN、CornerPointGrid、CuboidVolume、TetrahedronVolume、TriangularPrismVolume、TruncatedRegularGrid、RectifiedGrid | g3d_shape.shape | Geo3DML标准WKB扩展格式（见7.3）；RectifiedGrid仅params |

### 7.2 Standard GeoPackage Binary（核心类型）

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

### 7.3 Geo3DML标准WKB扩展格式（扩展类型）

扩展几何的BLOB编码采用Geo3DML标准自身定义的几何数据WKB扩展格式（Geo3DML标准§8.4.2、表18）。本扩展仅定义容器级约定（存储表、压缩、MultiTIN集合表示等）。存储形态为原始WKB二进制字节流（BLOB）；Base64仅用于XML base64Binary嵌入/导出时的转换，不是存储形态。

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

1. WKB风格：每记录以byteOrder（1字节）+wkbType（uint32）起始；字节序按各记录byteOrder标志处理（允许混合）；坐标float64，索引/计数uint32。完整结构定义以Geo3DML标准§8.4.2为准。
2. PointZ为完整OGC WKB PointZ：byteOrder+wkbType=1001+3个float64（29字节）。适用于WKBVertex.point、Pillar.headPos/tailPos、PlaneGrid.origin。
3. MultiTIN：标准未定义TIN集合类型码，以标准WKB GeometryCollection（wkbType=7）表示，numGeometries个成员均为WKBGeoTin。此为本扩展的容器级约定。
4. CornerPointGrid：体元存8个Pillar位置（double[8]），非完整角点坐标；WKBGeoCornerPointGridCell含valid（bool，1字节）+zValue（byte，0=elevation，1=length）+positions。Pillar按行优先（I-major）、体元按行-列-层顺序，与标准§8.3.4一致。
5. TriangularPrism：标准将顶/底面嵌为完整WKBTriangle记录；约定嵌入三角形的indexNo=0、neighborIndices全-1，vertexIndices分别取棱柱顶面/底面3个顶点索引；棱柱自身neighborIndices无邻接时填-1。
6. 邻接列表（NeighborList）无邻接时统一填-1（标准约定）。

（3）双写入路径：

| # | 路径 | 触发场景 | 行为 | 保真 |
|---|---|---|---|---|
| 1 | 字节拷贝 | 导入base64Binary模式XML，或自其它GeoPackage复制 | Base64解码后原样存储WKB字节流（或直接拷贝） | 位级无损：保留显式IndexNo、NeighborList、byteOrder |
| 2 | 合成 | 自SDK几何对象写出（文本模式XML导入或程序化构建） | 按标准结构生成WKB：IndexNo取顺序值，NeighborList填-1；CornerPointGrid须将SDK完整角点坐标投影到Pillar得到positions（按zValue取Z或距离） | 合规；邻接信息缺失（源数据本无）；CornerPointGrid为真实转码 |

（4）读取与权威性：BLOB为权威存储；解码为SDK几何对象是有损视图（SDK API无邻接存储、用位置索引，显式IndexNo/NeighborList被丢弃）。导出XML时，字节拷贝路径可将BLOB直接Base64编码还原原嵌入流；合成路径自SDK对象重新生成文本或base64。

### 7.4 params（JSON，TEXT列）

| # | kind | params内容 |
|---|---|---|
| 1 | RectifiedGrid | {"origin":[x,y,z],"axisI":[x,y,z],"axisJ":[x,y,z],"axisK":[x,y,z],"low":[i,j,k],"high":[i,j,k]} |
| 2 | Annotation | {"labels":["标注1","标注2",...]}（与点序一一对应） |
| 3 | 其余 | NULL |

TruncatedRegularGrid的平面网格参数已含于WKB载荷（WKBGeoTruncatedRegularGridPlaneGrid），CornerPointGrid的zValue已含于WKB体元记录，均不再存params。RectifiedGrid的变换矩阵读取时重算，不存储。

### 7.5 压缩

压缩属容器级包装，非标准编码的一部分。shape字节流一律经zlib（RFC 1950）压缩，读取时先解压再按WKB解析。标准WKB每记录含5字节头及IndexNo/邻接表，重复头部可压缩性高。

### 7.6 可选二维预览几何

写入端选项（默认关闭）：为TIN等扩展几何在要素表geom列额外写入降级表示（如TIN→MULTIPOLYGON Z），供通用GIS预览。开启时g3d_shape仍为权威数据，读取端忽略预览几何。默认不启用，避免数据冗余与不一致。

## 8. 属性场值数组编码

### 8.1 编码布局（小端）

| # | value_type | encoding | 布局 |
|---|---|---|---|
| 1 | Double | f64 | float64[count] |
| 2 | Integer | i32 | int32[count] |
| 3 | Boolean | u8 | uint8[count]，0/1 |
| 4 | Text/Category | text | uint32 offsets[count+1] + UTF-8字节串；第i个值为字节区间[offsets[i], offsets[i+1])；空串为等值偏移 |

values列一律为上述字节流的zlib压缩结果。chunked=1时values列为NULL，压缩字节流分块存于g3d_property_values_chunk，读取时按chunk_no升序拼接后再解压/解码（见6.9）。

### 8.2 一致性约束（读写层校验）

1. value_count必须等于目标几何对应采样目标的元素数（顶点数/边数/面片数/体元数）；边数由几何拓扑推算（TIN三角形边去重等），读取端校验失败即报错。
2. 同一属性场内各字段value_count一致。
3. RectifiedGrid体元数=(highI-lowI)*(highJ-lowJ)*(highK-lowK)；CornerPointGrid体元数=dimI*dimJ*dimK。
4. chunked=1时values须为NULL且分块行齐全（chunk_no自0连续）；chunked=0时values非NULL。

## 9. 坐标参照系约定

### 9.1 存储位置

1. 标准表 gpkg_spatial_ref_sys：srs_name、srs_id、organization、organization_coordsys_id、definition（WKT1）、description。
2. CRS WKT扩展列 definition_12_063：WKT2定义，可表达复合坐标系与垂直分量。按1.4 Annex F.10，优先使用OGC 12-063r5（WKT2:2015）与18-010r7（WKT2:2019）的公共语法，仅在必要时（如动态CRS构造）使用18-010r7独有语法；两列均有值时definition_12_063优先。
3. 自定义表 g3d_crs_source：无损保留Geo3DML元数据中的原始CRS字符串。

### 9.2 Geo3DML CRS到srs_id的映射规则

Geo3DML的CRS信息位于ModelMetadata：CoordRefSysID（字符串标识）、CoordRefSysParam、VerticalRefSysCategory、VerticalRefSysValue。映射规则：

| # | 输入情形 | 处理 |
|---|---|---|
| 1 | 可解析为EPSG代码（如"EPSG:4326"、"urn:ogc:def:crs:EPSG::4326"） | srs_id=EPSG代码，organization='EPSG'，organization_coordsys_id=代码；definition/definition_12_063取内置WKT库。 |
| 2 | 已知投影/地理CRS但非EPSG编号 | 按名称匹配内置WKT库；匹配成功按情形1处理。 |
| 3 | 局部工程坐标系（无公共定义） | 分配自定义srs_id（从1000000起递增），organization='Geo3DML'；definition写WKT1 LOCAL_CS，definition_12_063写WKT2 ENGCRS（工程坐标系，基准面名称取CRS标识）。 |
| 4 | 无法识别且无WKT来源 | 写入失败并报错（不静默使用undefined）；写入端选项允许调用者显式提供WKT。 |

CoordRefSysID为权威名（如"EPSG"）且CoordRefSysParam为数字代码时，组合为EPSG代码按情形1处理（Geo3DML样例数据即此形式）。EPSG引用支持"EPSG:<代码>"、"urn:ogc:def:crs:EPSG:<版本>:<代码>"、"http(s)://www.opengis.net/def/crs/EPSG/<版本>/<代码>"三种写法，不区分大小写。非空且无法按情形1/2识别的标识按情形3处理；标识非空但无法识别且无显式WKT时按情形4报错。CoordRefSysID与CoordRefSysParam均为空（源数据缺少CRS元数据）时取srs_id=-1（undefined Cartesian），不臆造WKT。

垂直参照系：VerticalRefSysCategory/Value原样存入g3d_crs_source；若能识别为已知垂直CRS（如EPSG高程基准），在definition_12_063中构造COMPD_CRCS复合坐标系（水平分量+VERTCRS垂直分量）；否则仅保留原始字符串，不臆造WKT。

### 9.3 WKT来源

内置常用CRS的WKT1/WKT2对照库（构建期从PROJ/GDAL数据生成，源码内嵌，避免运行时依赖GDAL）；覆盖EPSG:4326、4979、常用高斯-克吕格/UTM投影带、CGCS2000系列。未覆盖的代码允许写入端选项注入WKT。

### 9.4 关联约定

1. CRS以模型为粒度：一个Model内全部要素类共用其CRS；要素表gpkg_geometry_columns.srs_id、gpkg_contents.srs_id、g3d_shape.srs_id均取该值。
2. 同一文件内多个模型使用同一水平CRS时共享同一srs_id行；g3d_crs_source按完整原始字符串（水平+垂直）去重，水平CRS相同而垂直元数据不同时按模型保留多行；水平CRS原始字符串冲突时报错，以首次写入为准。
3. 除srs_id为0或-1的行外，definition与definition_12_063至少一列须为有效定义（1.4 Annex F.10要求）；本扩展约定两列均写入有效值。

## 10. 元数据约定

### 10.1 存储策略

采用"XML片段为权威 + 关键列反范式化"的双层存储：

1. 权威存储：Metadata扩展表 gpkg_metadata，metadata列存Geo3DML元数据XML片段（UTF-8），mime_type='text/xml'，md_standard_uri=Geo3DML命名空间URI（v1为 http://www.cgs.gov.cn/geo3dml ，v2以实际标准命名空间为准）。XML片段与Geo3DML标准元素一一对应，保证无损往返。
2. 查询便利：常用元数据字段反范式化为 g3d_project / g3d_model 的列，每次写入时从元数据对象重新生成。读取时以gpkg_metadata中的XML为准重建元数据对象。
3. 元数据XML片段由读写层内置的轻量序列化器生成/解析（元素结构与Geo3DML XML读写实现保持一致），不依赖完整XML文档上下文。

### 10.2 元数据文档与引用登记

| # | 元数据对象 | gpkg_metadata.md_scope | gpkg_metadata_reference.reference_scope | table_name | row_id_value | md_parent_id |
|---|---|---|---|---|---|---|
| 1 | ProjectMetadata | dataset | geopackage | NULL | NULL | NULL |
| 2 | ModelMetadata | dataset | row | g3d_model | 模型行id | 工程元数据id |

timestamp列写ISO 8601当前时间，格式遵循YYYY-MM-DDTHH:MM:SS.SSSZ严格模板。独立模型包（无工程）时，模型元数据reference_scope仍为row，md_parent_id为NULL。按Metadata扩展Requirement 97，geopackage级引用的table_name/column_name/row_id_value须为NULL；row级引用的table_name须已登记gpkg_contents，故g3d_model登记为attributes表（见6.1）。

### 10.3 元数据字段映射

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

## 11. 可视化参数约定

### 11.1 样式

样式对象树（Style/StyleRule/Symbolizer/PBRMaterial）整体序列化为Geo3DML XML片段存g3d_style.style_xml（BLOB），不拆解为关系表：

1. style_xml为Geo3DML `<Style>`元素片段（UTF-8），含FeatureTypeStyle、StyleRuleEqualTo、各类Symbolizer与PBRMaterial全部参数（baseColor、emissiveColor、metallic、roughness、specularColor、indexOfRefraction、纹理引用等）。
2. 片段中纹理ImageURI改写为内部URI：`gpkg-texture:<纹理g3d_id>`（见11.3）。
3. gpkg_data_columns登记style_xml的mime_type='application/xml'。
4. 读取端解析片段重建Style对象；纹理URI按内部scheme从g3d_texture解析。

### 11.2 纹理内嵌与导出

写入流程：解析样式中ImageURI→data URI直接解码取字节；本地路径以源XML文件目录为基准解析→读入图片字节→写入g3d_texture（无gml:id的纹理生成内部g3d_id）→样式片段中URI改写为gpkg-texture:<g3d_id>。图片内嵌后GeoPackage文件完全自包含，消除外挂图片依赖。纹理图片读取失败按错误处理，不静默丢弃。

导出XML流程：将g3d_texture图片BLOB编码为data URI写入XML，网络URL原样保留，不产出伴随图片文件。上层应用统一处理从XML与GeoPackage读入的纹理data URI。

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

登记行：base_table_name='g3d_style'，related_table_name='g3d_texture'，relation_name='media'，mapping_table_name='g3d_style_texture'。g3d_style与g3d_texture同时登记gpkg_contents（data_type='attributes'）。映射行由样式片段中的纹理引用派生。

### 11.4 场景样式与光源

场景样式与光源按6.12节表存储；光源上限8个，写入端校验。

### 11.5 Actor不持久化

Actor是图层内要素的渲染绑定对象，由要素与样式派生。Geo3DML XML写出时亦将Actor合成按要素ID匹配的样式规则，而非独立持久化。本扩展保持一致：Actor不建表，由读取端重建。Actor的运行时可见性状态不属于Geo3DML交换语义，不存储。

## 12. 空间索引约定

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

不得创建已弃用的update1、update3触发器。初始装载按1.4模板：

```sql
INSERT OR REPLACE INTO rtree_<t>_<c>
SELECT fid, ST_MinX(geom), ST_MaxX(geom), ST_MinY(geom), ST_MaxY(geom)
FROM <t> WHERE geom NOT NULL AND NOT ST_IsEmpty(geom);
```

实现要求：

1. 标准触发器模板依赖ST_MinX/ST_MaxX/ST_MinY/ST_MaxY/ST_IsEmpty等SQL函数。写入端须向SQLite注册这些函数（可基于GP头包络与空标志实现，无需完整解析WKB），或引入提供这些函数的GeoPackage SQLite扩展。本扩展写入的几何均带XYZ包络，包络函数可直接读GP头实现。
2. RTree以float32存储包络。对大数值坐标（如高斯投影8位东坐标），包络按坐标量级外扩一个安全余量（如max(1e-3, |坐标|*1e-6)），查询命中后以geom精确包络复核，避免漏检。

### 12.2 几何三维索引（自定义）

SQLite RTree模块支持3-5维，为g3d_shape建立三维索引：

```sql
CREATE VIRTUAL TABLE rtree_g3d_shape_bbox USING rtree(id, minx, maxx, miny, maxy, minz, maxz);
```

注册于geo3dml_3d扩展（scope=write-only），触发器维护，float32同样外扩+精确复核（复核g3d_shape的double包络列）。写入端一律建立。

### 12.3 内容包络维护

gpkg_contents的min_x/min_y/max_x/max_y与last_change由标准Annex D触发器模板维护；g3d_feature_class与g3d_shape的包络列由写入端计算填充，更新要素时同步刷新。

## 13. 版本策略与兼容性

1. 扩展自身版本记录于g3d_info.extension_version（当前"1.0"），独立于GeoPackage容器版本（user_version=10400）。
2. 读取端打开容器时须校验：application_id、必备表、geo3dml_3d扩展注册与g3d_info版本；不支持的版本报错，不静默降级。
3. 几何编码遵从Geo3DML标准§8.4.2，与XML base64Binary嵌入流同构；容器级约定（MultiTIN集合表示、压缩、属性值分块、URI scheme）的演化通过扩展版本号管理。OGC未来若采纳官方GeoPackage三维扩展，编解码独立模块可替换，容器级迁移。
4. 核心表结构与GeoPackage 1.2读取器向后兼容（差异仅在触发器名与空几何编码）；GDAL 3.7.1起支持1.4（3.11起默认输出10400），更旧的客户端可能不识别user_version=10400。
5. 通用GIS软件仅能读写标准合规部分（属性、2D/2.5D几何、元数据、CRS、纹理媒体关联）；三维几何、属性场、要素关系、层级与样式须由支持本扩展的读写层解析。

## 14. 合规校验清单

支持本扩展的读写层应执行以下校验：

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
| 9 | 要素表二维RTree与1.4触发器组齐全（update5/update6/update7，无弃用的update1/update3），contents维护触发器齐全；g3d_shape三维RTree与维护触发器齐全 |
| 10 | 空几何编码符合Requirement 152（空标志、无包络、空Point为NaN坐标） |

往返保真要求：

1. 对象ID：全部gml:id字符串（g3d_id）逐字保留，不做大小写或格式规范化。
2. 坐标与数值：double二进制存储，位级一致。
3. 顺序：ordinal列保证模型、要素类、要素（fid序）、图层、样式、关系目标、光源顺序。
4. 属性值：NoData哨兵原值保留；NULL与哨兵语义区分。
5. 元数据：XML片段逐字保留（权威存储）。
6. 样式：经XML片段往返语义一致；纹理URI改写可逆（original_uri保留）。
7. base64模式XML与GeoPackage互转：BLOB与Base64解码字节流位级一致（字节拷贝路径）。

## 15. 判断*.gpkg文件是否为Geo3DML数据

判断分三层：先确认是GeoPackage容器，再确认注册了geo3dml_3d扩展，最后区分工程包/模型包（可选）。

1. 容器层：是不是GeoPackage

  > ```sql
  > PRAGMA application_id;   -- 须为 0x47504B47（"GPKG"）
  > PRAGMA user_version;     -- 须为 10400（GeoPackage 1.4.0）
  > ```

2. 扩展层：是不是Geo3DML数据

  检查是否注册了Geo3DML扩展：`geo3dml_3d`：

  > ```sql
  > -- 判据一：扩展注册（标准机制，任何GeoPackage读取器都可据此发现扩展）
  > SELECT COUNT(*) FROM gpkg_extensions WHERE extension_name = 'geo3dml_3d';
  > -- 判据二：扩展信息表（本扩展特有）
  > SELECT extension_version FROM g3d_info;   -- 当前须为 '1.0'
  > ```

  两者同时满足，即可判定该文件是按geo3dml_3d扩展存储Geo3DML数据。`gpkg_extensions.definition`列还给出扩展规范文档URI，供查阅表结构约定。

3. 内容层：工程还是独立模型（可选）

  一个文件至多一个工程，独立模型包则允许表`g3d_project`为空：

  > ```sql
  > SELECT COUNT(*) FROM g3d_project;   -- 1 → 工程包；0 → 独立模型包
  > SELECT COUNT(*) FROM g3d_model;     -- 须 ≥ 1，否则不是有效的Geo3DML数据包
  > ```

## 附录A：几何编码示例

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
