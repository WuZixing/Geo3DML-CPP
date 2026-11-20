#pragma once

#include "ColorMap.h"

namespace g3dvtk {

	/// @brief 以静态颜色表实现的色图。索引越界时钳制到表的两端。
	class TableColorMap : public ColorMap {
	public:
		/// @brief 构造函数。
		/// @param name 色图名称。
		/// @param table 颜色表。按行优先存储，每个颜色3个分量（R、G、B），每个分量取值[0,255]。
		/// @param size 颜色表中的颜色数目。
		TableColorMap(const std::string& name, const unsigned char* table, int size);
		virtual ~TableColorMap();

		/// @name 实现父类 ColorMap 定义的接口。
		///@{
		virtual std::string Name() const override;
		virtual int Size() const override;
		virtual void ColorAt(int i, unsigned char& r, unsigned char& g, unsigned char& b) const override;
		virtual void ColorAt(int i, double& r, double& g, double& b) const override;
		///@}

	private:
		std::string name_;
		const unsigned char* table_;
		int size_;
	};
}