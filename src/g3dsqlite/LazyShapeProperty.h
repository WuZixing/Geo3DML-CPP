// UTF-8编码
#pragma once

#include "Container.h"
#include "PropertyStore.h"

#include <geo3dml/ObjectFactory.h>
#include <geo3dml/ShapeProperty.h>
#include <memory>

namespace g3dsqlite {

	/// @brief 懒加载属性场代理：字段定义与元数据即时读取，值数组在首次访问时解码。
	/// 持有容器的共享所有权，保证值解码时数据库连接有效。
	class LazyShapeProperty : public geo3dml::ShapeProperty {
	public:
		LazyShapeProperty(std::shared_ptr<Container> container, std::int64_t propertyRowId,
			const PropertyRecord& record, geo3dml::ObjectFactory* factory);
		virtual ~LazyShapeProperty();

		virtual void FillDoubleValue(const std::string& fieldName, int numberOfValues, double v) override;
		virtual double DoubleValue(const std::string& fieldName, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& DoubleValue(const std::string& fieldName, int targetIndex, double v) override;
		virtual void FillTextValue(const std::string& fieldName, int numberOfValues, const std::string& v) override;
		virtual std::string TextValue(const std::string& fieldName, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& TextValue(const std::string& fieldName, int targetIndex, const std::string& v) override;
		virtual void FillIntValue(const std::string& fieldName, int numberOfValues, int v) override;
		virtual int IntValue(const std::string& fieldName, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& IntValue(const std::string& fieldName, int targetIndex, int v) override;
		virtual void FillBooleanValue(const std::string& fieldName, int numberOfValues, bool v) override;
		virtual bool BooleanValue(const std::string& fieldName, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& BooleanValue(const std::string& fieldName, int targetIndex, bool v) override;

		virtual double DoubleValue(int fieldIndex, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& DoubleValue(int fieldIndex, int targetIndex, double v) override;
		virtual std::string TextValue(int fieldIndex, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& TextValue(int fieldIndex, int targetIndex, const std::string& v) override;
		virtual int IntValue(int fieldIndex, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& IntValue(int fieldIndex, int targetIndex, int v) override;
		virtual bool BooleanValue(int fieldIndex, int targetIndex) const override;
		virtual geo3dml::ShapeProperty& BooleanValue(int fieldIndex, int targetIndex, bool v) override;

		virtual int GetValueCount(int fieldIndex) const override;
		virtual int GetValueCount(const std::string& fieldName) const override;

	private:
		bool EnsureLoaded() const;

		std::shared_ptr<Container> container_;
		std::int64_t propertyRowId_;
		geo3dml::ObjectFactory* factory_;
		mutable geo3dml::ShapeProperty* values_ = nullptr;
		mutable bool loadAttempted_ = false;
		mutable bool loadOK_ = false;
	};
}
