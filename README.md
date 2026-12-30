# Geo3DML-CPP

Geo3DML C++ SDK.

包含3个库：

1. **geo3dml**

定义Geo3DML规定的数据结构。
其中，几何数据结构是抽象的，开发者可以基于自有系统的内部数据结构来实现，以期达到导入导出Geo3DML数据时避免内存数据相互转换的目的。
实现方法根据自有系统的实际情况实现抽象类`geo3dml::ObjectFactory`定义的接口。这些接口包括创建各类几何对象，以及用于图层绘制的`geo3dml::Actor`对象。

作为参考，本库也提供了缺省实现：`geo3dml::DefaultObjectFactory`，包括缺省的几何对象与`geo3dml::Actor`。

编译&链接：

> ```
> include_directories(${GEO3DML_INCLUDE_DIRS})
> ...
> target_link_libraries(${xxx} ${GEO3DML_LIBRARIES})
> ```

2. **g3dxml**

Geo3DML XML文件读写库。仅支持UTF8编码。依赖`geo3dml`库。

编译&链接：

> ```
> include_directories(${G3DXML_INCLUDE_DIRS})
> ...
> target_link_libraries(${xxx} ${G3DXML_LIBRARIES})
> ```

3. **g3dsqlite**

扩展GeoPackage来存储Geo3DML数据。依赖`g3dxml`库。

编译&链接：

> ```
> set(USE_G3DSQLITE_LIBRARIES ON)
> ...
> include_directories(${G3DSQLITE_INCLUDE_DIRS})
> ...
> target_link_libraries(${xxx} ${G3DSQLITE_LIBRARIES})
> ```


4. **g3dvtk（已迁出）**

基于VTK实现Geo3DML几何数据结构的g3dvtk库已迁入[OpenGeo3D](https://gitee.com/zhizhi-link/OpenGeo3D)的核心库og3dCore（OpenGeo3D仓库的`Core/`目录），单元测试随迁。
命名空间`g3dvtk`与包含路径`<g3dvtk/...>`保持不变，类以`OG3DCORE_EXPORT`导出。

作为归档，本仓库的`g3d-vtk`分支保留了`g3dvtk`库的源码，但该分支不再随本仓库主分支或者og3dCore同步更新。

本仓库的主分支不再提供`USE_G3DVTK_LIBRARIES`选项与libG3DVTK目标。

5. **示例**

基于缺省工厂类读取文件。

>```C++
> #include <geo3dml/DefaultObjectFactory.h>
> #include <g3dxml/XMLReader.h>
> 
> //......
> std::string xmlFilePath = "d:\\data.xml";
> // 构造缺省的Geo3DML对象工厂。
> geo3dml::DefaultObjectFactory g3dFactory;
> // 读取文件。如构造 g3dxml::XMLReader 时使用 nullptr 指针，也将使用缺省的对象工厂。
> g3dxml::XMLReader xmlReader(&g3dFactory);
> geo3dml::Object* g3dObject = xmlReader.LoadXMLFile(xmlFilePath);  // 该方法可读取工程或者模型。
> // 检查返回的对象类型。
> geo3dml::Model* model = dynamic_cast<geo3dml::Model*>(g3dObject);
> if (model != NULL) {
>   // 按模型处理。
>   // ......
> } else {
>   geo3dml::Project* project = dynamic_cast<geo3dml::Project*>(g3dObject);
>   if (project != NULL) {
>     project->BindFeatureClassesToLayers(&g3dFactory); // 将要素类与图层绑定起来。
>     // 按工程中的*geo3dml::Map*和*geo3dml::Model*来处理。
>     // ......
>   }
> }
>```

详细示例可参考项目[OpenGeo3D@Github](https://github.com/WuZixing/OpenGeo3D)或者[OpenGeo3D@Gitee](https://gitee.com/zhizhi-link/OpenGeo3D)。
