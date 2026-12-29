# 测试

## 单元测试

基于GoogleTest，覆盖geo3dml核心库与g3dxml读写库，不依赖VTK。

配置与运行（以vcpkg提供GoogleTest为例）：

```
cmake -S . -B build -DBuild_Geo3DML_CPP_Test=ON -DCMAKE_TOOLCHAIN_FILE=<vcpkg目录>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

若vcpkg工具链与本机CMake版本不兼容（表现为编译器ABI探测阶段try_compile失败），可不使用工具链，直接以`GTest_DIR`指向vcpkg经典模式安装目录中的GTest配置：

```
cmake -S . -B build -DBuild_Geo3DML_CPP_Test=ON -DGTest_DIR=<vcpkg目录>/installed/x64-windows/share/gtest
```

测试目标构建时会自动将GTest的动态库复制到可执行文件所在目录。

g3dvtk的单元测试（几何构建、索引校验、颜色映射、属性场、GeoPackage纹理）已随g3dvtk库迁入OpenGeo3D核心库，见OpenGeo3D仓库`Core/test/unit/g3dvtk/`（目标`og3dCoreUnitTest`）。

用例源码位于`unit/`目录，按模块组织：

- `unit/geo3dml/`：核心数据结构与数学（关系类型映射、Context、角点网格、矩阵/向量/包围盒、规则网格、字段与字段值、工具函数与颜色、所有权语义）。
- `unit/g3dxml/`：编码探测、XML读取、样式写出、读写往返、畸形输入健壮性。
- `unit/g3dsqlite/`：GeoPackage存储（容器、几何编解码、CRS、元数据、要素表、WKB、形状与属性存储、层级、样式、空间索引、读写往返、校验）。
- `unit/GeometryCompare.*`：测试用对象比较工具。

样例数据位于`data/`目录，通过编译期宏`TEST_DATA_DIR`注入路径；测试输出写入系统临时目录下的`geo3dml-unit-test`子目录。

## 手工冒烟示例

`src/example/main.cpp`为基于缺省工厂类的手工读写示例，启用`Build_Geo3DML_CPP_Example=ON`时编译为`libGeo3DMLExample`目标，不参与自动化测试。