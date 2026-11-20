# Vendored libxml2

本目录直接保存 libxml2 源码，使 Geo3DML-CPP 不从外部获取依赖。

- 版本：2.15.4（见 `VERSION` 文件）。
- 来源：https://github.com/GNOME/libxml2 的 `v2.15.4` 标签（与 GNOME 官方发布包 `libxml2-2.15.4.tar.xz` 同源）。
- 许可证：见 `Copyright`（MIT 风格）。

## 裁剪范围

仅保留编译所需文件：

- 根目录：参与编译的 `.c` 源文件、内部头文件 `libxml.h` 与 `timsort.h`、配置模板 `config.h.cmake.in`、`VERSION`、`Copyright`；
- `codegen/`：源码引用的预生成数据文件（`ranges.inc`、`charset.inc`、`escape.inc`、`unicode.inc`）；
- `include/libxml/`：全部公共头文件及 `xmlversion.h.in` 模板；
- `include/private/`：内部头文件。

上游仓库中的测试、文档、示例、Python 绑定、构建辅助脚本等未纳入。

## 构建方式

`CMakeLists.txt` 为本仓库自定义的精简构建脚本（参考上游 CMake 构建）：

- 特性开关沿用历史 vendored 构建的配置：不启用 iconv、zlib、HTML、HTTP、SAX1；编码支持 UTF-8 与内置 ISO-8859-X；
- `config.h` 与 `libxml/xmlversion.h` 生成到构建目录（`CMAKE_CURRENT_BINARY_DIR`），不写回源码目录；
- 编译为对象库 `g3dlibxml2`，其目标文件并入 `libG3DXML` 静态库，下游只需链接 `libG3DXML`；
- 通过缓存变量 `G3DLIBXML2_INCLUDE_DIRS`（公共头目录 + 生成头目录）与 `G3DLIBXML2_LINK_LIBRARIES`（Threads、dl、m、bcrypt 等平台依赖）向消费方传播。

## 升级方法

从上游获取新版本源码后，按上述裁剪范围覆盖本目录文件，核对 `CMakeLists.txt` 中的源文件列表与平台检查项是否随上游变化（对照上游 `CMakeLists.txt`），然后重新编译并运行单元测试。
