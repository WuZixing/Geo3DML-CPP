# GeoPackage存储Geo3DML三维地质模型可行性评估

版本：v1.0.0
日期：2026-11-29
评估对象：以GeoPackage（OGC GeoPackage Encoding Standard）作为Geo3DML三维地质模型的存储载体。

## 一、结论摘要

方案总体可行，但属于"有条件可行"：

1. GeoPackage核心标准（要素表、几何类型、空间索引）面向二维/2.5D矢量数据，无法直接表达Geo3DML的体元几何、属性场、工程-模型-地图层级与样式信息。
2. GeoPackage提供规范的扩展机制（在gpkg_extensions中注册），允许在保持容器合规的前提下增加自定义表与编码。社区已有三维模型扩展草案（ecere/gpkgext-3dmodels）作为先例。
3. 推荐路线：标准合规部分（属性、2D/2.5D几何、元数据、坐标参照系、要素关系）按核心标准与已采纳扩展存储；三维几何、属性场、层级结构、样式等以注册的自定义扩展存储。
4. 收益：单文件自包含、SQL随机访问与增量更新、二进制无损精度、属性数据可被GIS生态直接读写。代价：三维部分不被通用GIS软件原生识别，互操作收益限于标准合规部分；自定义编码与读写层是主要工作量。

若目标是"任何GIS软件都能完整打开三维地质模型"，GeoPackage核心标准做不到，需另选可视化格式（3D Tiles、I3S、glTF等）；但那类格式不承载地质语义与属性场，不能作为Geo3DML的等价替代，只宜作渲染导出目标。

## 二、数据模型对照

### 2.1 Geo3DML对象模型（据本仓库代码）

层级结构：Project → Model（Drill/Section/Model3D/Isogram/Other）→ FeatureClass → Feature → Geometry + 属性值；Model内另有FeatureRelation；Project → Map → Layer → Style/Actor；各级附元数据，工程级有SceneStyle。

几何类型清单：

| # | 类型 | 结构特征 | 备注 |
|---|---|---|---|
| 1 | Point | 单点三维坐标 | |
| 2 | LineString | 顶点序列 | |
| 3 | MultiPoint / MultiLineString | 点/线集合 | |
| 4 | TIN | 顶点数组 + 三角形顶点索引 | 右手系定向 |
| 5 | MultiTIN | 多个TIN的组合 | |
| 6 | CornerPointGrid | 柱线（pillar）+ 角点网格体元 | 含体元有效性标志 |
| 7 | CuboidVolume | 长方体体元集合 | |
| 8 | TetrahedronVolume | 顶点数组 + 四面体顶点索引 | v2起支持 |
| 9 | TriangularPrismVolume | 广义三棱柱体元集合 | |
| 10 | TruncatedRegularGrid | 顶点 + 面片 + 体元（面片索引） | v2起支持 |
| 11 | RectifiedGrid | 原点 + 三轴向量 + 网格范围 | 参数化规则网格，v2起支持 |

其它关键结构：

- 属性场ShapeProperty：定义域为顶点/边/面片/体元四类采样目标，值域为多字段（Boolean/Integer/Double/Text），带版本号、时间戳与NoData定义。
- 字段Field：Text/Integer/Double/Boolean/Category/Object六种类型，附Label、Uom、Definition、Description、NoDataValue。
- 要素关系FeatureRelation：7类地质关系（通用、地质历史、接触、侵入、地质构造、聚合、边界），含源/目标要素及角色。
- 样式：Point/Line/Surface/GeoDiscreteCoverage符号化器、PBR材质、纹理（图片URI或国标图例符号）、场景样式。
- 标识：对象ID为UUID字符串；元数据中坐标参照系为字符串标识，含垂直参照系描述。

### 2.2 GeoPackage能力边界

- 容器：SQLite 3单文件；必备表gpkg_spatial_ref_sys、gpkg_contents、gpkg_geometry_columns。
- 要素表：fid INTEGER主键 + 属性列 + 几何BLOB（Standard GeoPackage Binary，头部标志支持Z/M坐标）；gpkg_geometry_columns以z/m列声明高程/度量值（禁止/必须/可选）。
- 核心几何类型仅8种线性类型：GEOMETRY、POINT、LINESTRING、POLYGON、MULTIPOINT、MULTILINESTRING、MULTIPOLYGON、GEOMETRYCOLLECTION。TIN、POLYHEDRALSURFACE等扩展几何类型在1.0/1.1中曾存在，1.2起移出核心；截至目前（现行版本1.4）没有OGC采纳的三维几何扩展。
- 空间索引：RTree虚拟表仅二维（minx/maxx/miny/maxy）。
- 已采纳扩展及GDAL支持情况：Metadata（ISO 19115元数据）、Schema（gpkg_data_columns等字段语义与约束）、CRS WKT（WKT2定义，可表达复合/垂直坐标系）、Related Tables（表间关系）、瓦片类（WebP、非2幂级、Tiled Gridded Coverage）。GDAL对前四类均有支持。
- 非空间表：gpkg_contents.data_type='attributes'（1.2起官方支持）。
- 社区先例：ecere/gpkgext-3dmodels草案（glTF/E3D模型BLOB + 放置点或批量瓦片，面向可视化场景，非地质属性体）；NGA Feature Style Extension（要素样式，非OGC采纳）。
- Tiled Gridded Coverage扩展面向二维网格覆盖，RectifiedGrid的属性场理论上可借鉴，但三维需分层堆叠，收益有限，不建议削足适履。

### 2.3 逐项映射

| # | Geo3DML概念 | GeoPackage对应 | 契合度 | 说明 |
|---|---|---|---|---|
| 1 | FeatureClass/Feature属性 | 要素表 + 属性列 | 高 | Text/Category→TEXT，Integer/Boolean→INTEGER，Double→REAL；Object类型无对应，需序列化或拒绝；UUID与整型fid需映射 |
| 2 | Field语义（Label/Uom/Definition/NoData） | Schema扩展 | 中 | 名称/描述/约束可覆盖；Uom与NoData需补充列或扩展表 |
| 3 | Point/LineString/MultiPoint/MultiLineString | 核心几何类型（带Z） | 高 | 钻孔轨迹、剖面线等可直接合规存储 |
| 4 | TIN/MultiTIN | 无核心类型 | 低 | 可降级为MULTIPOLYGON Z（丢失共享顶点拓扑、体积膨胀），或自定义BLOB |
| 5 | 六类体几何 | 无对应 | 无 | 必须自定义扩展编码 |
| 6 | ShapeProperty属性场 | 无对应 | 无 | 需自定义辅助表，按采样目标与字段组织 |
| 7 | FeatureRelation | Related Tables扩展 | 中 | 关系结构可表达；地质关系类型与角色需附加列 |
| 8 | Project/Model/Map/Layer层级 | 无对应 | 无 | 自定义表，或整体序列化为XML/JSON BLOB |
| 9 | 元数据（含垂直参照系） | Metadata扩展 + CRS WKT扩展 | 中高 | ISO 19115 XML承载；局部坐标系需注册自定义CRS |
| 10 | Style/Symbolizer/PBR/纹理 | 无核心对应 | 无 | 样式序列化BLOB；纹理图片BLOB内嵌 |
| 11 | 三维空间查询 | RTree仅2D | 低 | 需自建三维索引，或XY索引 + Z范围过滤 |

## 三、技术路线比较

| # | 路线 | 信息完整性 | 标准合规 | 生态互操作 | 实现成本 | 评价 |
|---|---|---|---|---|---|---|
| A | 纯核心标准GeoPackage | 低（体模型丢失或降级） | 完全 | 好 | 低 | 不能作为完整方案 |
| B | GeoPackage容器 + 注册自定义扩展（标准部分合规） | 完整 | 容器合规 + 扩展注册 | 标准部分好 | 中 | 推荐 |
| C | B的简化：几何以Geo3DML XML片段BLOB存储 | 完整 | 同上 | 同上 | 中低 | 可作原型过渡；几何不可SQL查询、体积大 |
| D | 纯SQLite自定义schema（g3dsqlite原设想） | 完整 | 不合规 | 仅SQLite通用工具 | 中低 | 放弃GeoPackage身份与生态 |

说明：

- A不可行的根本原因：核心几何类型不含TIN与体元，属性场无容身之处。
- B相对D的增量成本主要是元数据表维护与扩展注册，换来GIS工具对属性/2D部分的直接读写能力，以及"GeoPackage"的标准身份。
- C复用g3dxml序列化，开发最快，但失去二进制精度与体积优势，无法按几何查询，建议仅作原型验证。
- 3D Tiles/I3S/glTF等可视化格式可作渲染导出目标，不宜作主存储：丢失地质语义、属性场与要素关系。

## 四、关键技术问题与风险

1. 三维几何编码无官方标准。需自行设计二进制格式（类型标签 + 维度参数 + double顶点数组 + 整型索引数组），并纳入扩展定义文档。风险：OGC未来若采纳三维扩展，存在迁移成本。对策：编码带版本号；结构贴近Geo3DML XML语义，降低迁移难度。
2. 生态互操作有限。QGIS/GDAL/ArcGIS只能读写标准合规部分；三维几何与属性场需本SDK或OpenGeo3D解析。应明确宣传边界，避免"通用GIS可直接打开三维模型"的误解。
3. 数据规模与索引。体元模型可达百万级单元：属性场按"每字段一列BLOB"存储而非逐行；大BLOB分块（SQLite单BLOB默认上限约1GB）；空间查询用XY RTree + Z范围列，或自定义八叉树索引表；按需懒加载，避免整模型读入内存。
4. ID体系。Geo3DML用UUID字符串，gpkg要素表要求INTEGER fid：要素表设uuid TEXT UNIQUE列，跨表引用一律用uuid，fid仅作容器内主键。
5. 坐标参照系。Geo3DML元数据中CRS为字符串标识（含局部工程坐标系）与垂直参照系描述；gpkg_spatial_ref_sys要求整型srs_id与WKT定义。需建立CRS注册/映射逻辑：局部坐标系以自定义CRS登记，垂直基准借助CRS WKT扩展的复合CRS表达。
6. 精度与体积。SQLite REAL为8字节double，二进制存储无损，优于XML文本；顶点/索引数组可压缩（如zlib）后存BLOB。
7. 并发与事务。SQLite WAL模式支持多读单写，符合建模软件单写者场景；批量导入以事务包裹。
8. 工程基础。g3dsqlite目前为空壳（Reader.h/cpp各2行，构建选项默认OFF）；需经vcpkg引入sqlite3（或SQLiteCpp）依赖。新存储层必须自带XML→GeoPackage→XML往返比对测试，防止重蹈代码评审揭示的读写不对称问题。
9. 样式与纹理。无标准对应物，按BLOB存储（样式可复用g3dxml的XML序列化）；纹理内嵌后彻底解决Geo3DML多文件工程的外挂图片依赖，是单文件方案的显著收益。

## 五、推荐方案概要（路线B）

扩展名建议：geo3dml_3d（在gpkg_extensions注册，scope=read-write，definition指向扩展规范文档URI）。

表结构草案：

| # | 表 | 类别 | 内容 |
|---|---|---|---|
| 1 | gpkg_spatial_ref_sys / gpkg_contents / gpkg_geometry_columns | 核心 | 容器合规基座 |
| 2 | 每FeatureClass一张要素表 | 核心 | fid、uuid、属性列、geom（2D/2.5D几何） |
| 3 | gpkg_data_columns / gpkg_data_column_constraints | Schema扩展 | 字段语义与约束 |
| 4 | gpkg_metadata / gpkg_metadata_reference | Metadata扩展 | 工程/模型元数据 |
| 5 | gpkgext_relations及映射表 | Related Tables扩展 | 要素关系，附加地质类型与角色列 |
| 6 | g3d_project / g3d_model / g3d_map / g3d_layer | 自定义 | 层级结构与样式绑定 |
| 7 | g3d_shape | 自定义 | 三维几何：类型、参数、几何BLOB、外包盒 |
| 8 | g3d_shape_property / g3d_property_field / g3d_property_values | 自定义 | 属性场：采样目标、字段定义、按字段列式BLOB值、版本信息 |
| 9 | g3d_style / g3d_texture | 自定义 | 样式BLOB、纹理图片BLOB |
| 10 | g3d_shape_index（可选） | 自定义 | 三维空间索引 |

读写层：g3dsqlite库提供Writer/Reader，接口风格对齐g3dxml（文件级Load/Write，ObjectFactory注入）；几何BLOB编解码独立成模块，便于将来替换为官方扩展编码。

## 六、实施路径与工作量

| # | 阶段 | 内容 | 估计工作量 |
|---|---|---|---|
| 1 | 规范设计 | 扩展schema、几何BLOB编码、CRS映射规则、版本策略 | 1周 |
| 2 | 合规基座 | SQLite依赖、容器创建、要素表/属性/元数据/CRS读写 | 2周 |
| 3 | 三维扩展 | 几何、属性场、关系、样式、纹理读写 | 2–3周 |
| 4 | 验证与工具 | 往返测试、example-1转换样例、文档 | 1–2周 |

合计约6–8人周。阶段2完成即有可用中间产物（属性与2D部分合规存储）；阶段3可先覆盖TIN与规则网格等高频类型，再补齐其余体元类型。

## 七、结论

1. 以GeoPackage为容器存储Geo3DML三维地质模型在技术上可行，推荐"核心标准合规 + 注册自定义扩展"的混合路线。
2. 不可行的是"仅用GeoPackage核心标准完整表达Geo3DML"：体元几何与属性场超出核心标准能力，且无已采纳的三维扩展可套用。
3. 方案的主要价值是单文件自包含、SQL访问、无损精度与属性数据的生态互操作；主要代价是三维部分依赖自有读写层，以及自定义编码的长期维护。
4. 建议先完成扩展规范设计评审，再按阶段实施，并将往返一致性测试作为验收门槛。
