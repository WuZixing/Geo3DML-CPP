# g3dconvert命令行工具

Geo3DML XML与GeoPackage互转及合规校验工具。构建选项`Build_Geo3DML_CPP_Tools=ON`（要求`USE_G3DSQLITE_LIBRARIES=ON`）。

## 用法

```
g3dconvert xml2gpkg <input.xml> <output.gpkg> [选项]
g3dconvert gpkg2xml <input.gpkg> <output.xml>
g3dconvert validate <input.gpkg>
```

### xml2gpkg选项

| # | 选项 | 说明 |
|---|---|---|
| 1 | --schema-version <1.0\|2.0\|2.x> | 源数据标准版本，缺省按文件命名空间探测 |
| 2 | --no-compress | 不启用BLOB压缩 |
| 3 | --no-index | 不建立空间索引 |
| 4 | --no-embed-textures | 不内嵌纹理图片 |
| 5 | --preview | 为TIN/MultiTIN写降级预览几何（MULTIPOLYGON Z） |
| 6 | --chunk-threshold-mb <N> | 属性值BLOB分块阈值，缺省32 |

纹理相对路径以输入XML文件目录为基准解析。工程导出为单个GeoPackage文件；独立模型文件同样支持。

### gpkg2xml

内嵌纹理图片导出为输出XML同目录文件，样式中的gpkg-texture URI还原为导出文件名。输出标准版本取自g3d_info.geo3dml_schema_version。工程导出时模型/地图按XInclude分文件写入同目录。

### validate

执行设计文档15.1节合规校验清单，全部通过时输出"合规校验通过"，否则逐条输出问题并以非零码退出。

## 示例

```
g3dconvert xml2gpkg data/example-1/project.xml data/example-1.gpkg --schema-version 2.0
g3dconvert validate data/example-1.gpkg
g3dconvert gpkg2xml data/example-1.gpkg output/project.xml
```

data/example-1为v1/v2混合命名空间数据（工程根为v1，部分模型含v2体几何），转换样例使用2.0版本以支持全部几何类型。
