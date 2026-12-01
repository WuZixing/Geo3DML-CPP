#!/usr/bin/env python3
# UTF-8编码
"""从PROJ数据库（经pyproj）生成内置CRS WKT对照库BuiltinCRSData.cpp。

用法：python generate_builtin_crs.py
依赖：pyproj（pip install pyproj）。生成结果固化于源码，构建期与运行期均不依赖pyproj/PROJ/GDAL。
WKT1取WKT1_GDAL（三维地理CRS无法表达时降级为其二维形式），WKT2取WKT2_2015（OGC 12-063r5语法）。
"""

import os
import pyproj
from pyproj import CRS
from pyproj.crs import CompoundCRS

HORIZONTAL_CODES = (
    [4326, 4979, 4214, 4610, 4490]
    + list(range(4491, 4555))      # CGCS2000 高斯-克吕格（6度带、3度带，带号与中央经线两种系列）
    + list(range(21413, 21424))    # 北京1954 高斯-克吕格 6度带 13-23
    + list(range(21473, 21484))    # 北京1954 高斯-克吕格 中央经线系列
    + list(range(2327, 2391))      # 西安1980 高斯-克吕格（6度带、3度带）
    + list(range(32601, 32661))    # WGS 84 / UTM 北半球 1-60带
    + list(range(32701, 32761))    # WGS 84 / UTM 南半球 1-60带
)
VERTICAL_CODES = [5736, 5737, 5773, 3855]

ALIASES = [
    ("WGS84", 4326),
    ("CGCS2000", 4490),
    ("CGCS2000坐标系", 4490),
    ("2000国家大地坐标系", 4490),
    ("国家2000坐标系", 4490),
    ("北京54", 4214),
    ("1954北京坐标系", 4214),
    ("1954年北京坐标系", 4214),
    ("西安80", 4610),
    ("1980西安坐标系", 4610),
    ("1980年西安坐标系", 4610),
    ("1985国家高程基准", 5737),
    ("1985年国家高程系", 5737),
    ("1985国家高程系", 5737),
    ("1985年黄海高程系", 5737),
    ("黄海1985", 5737),
    ("1956年黄海高程系", 5736),
    ("1956黄海高程系", 5736),
    ("黄海1956", 5736),
    ("EGM96", 5773),
    ("EGM2008", 3855),
]


def cpp_literal(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def wkt_pair(code):
    crs = CRS.from_epsg(code)
    try:
        wkt1 = crs.to_wkt(version="WKT1_GDAL")
    except Exception:
        wkt1 = crs.to_2d().to_wkt(version="WKT1_GDAL")
    wkt2 = crs.to_wkt(version="WKT2_2015")
    assert CRS.from_wkt(wkt1) is not None
    assert CRS.from_wkt(wkt2) is not None
    return crs.name, wkt1, wkt2


def emit_entries(entries):
    lines = []
    for code, (name, wkt1, wkt2) in entries:
        lines.append("\t{ %d, %s, %s, %s }," % (code, cpp_literal(name), cpp_literal(wkt1), cpp_literal(wkt2)))
    return "\n".join(lines)


def main():
    horizontal = [(code, wkt_pair(code)) for code in HORIZONTAL_CODES]
    vertical = [(code, wkt_pair(code)) for code in VERTICAL_CODES]

    compound = CompoundCRS(
        "WGS 84 + Yellow Sea 1985 height",
        [CRS.from_epsg(4326), CRS.from_epsg(5737)],
    )
    hwkt2 = CRS.from_epsg(4326).to_wkt(version="WKT2_2015")
    vwkt2 = CRS.from_epsg(5737).to_wkt(version="WKT2_2015")
    assembled = 'COMPOUNDCRS["WGS 84 + Yellow Sea 1985 height",' + hwkt2 + "," + vwkt2 + "]"
    assert CRS.from_wkt(assembled).name == compound.name
    hwkt1 = CRS.from_epsg(4326).to_wkt(version="WKT1_GDAL")
    vwkt1 = CRS.from_epsg(5737).to_wkt(version="WKT1_GDAL")
    assembled1 = 'COMPD_CS["WGS 84 + Yellow Sea 1985 height",' + hwkt1 + "," + vwkt1 + "]"
    assert CRS.from_wkt(assembled1).name == compound.name

    output = []
    output.append("// UTF-8编码")
    output.append("// 本文件由generate_builtin_crs.py自PROJ %s数据库生成，请勿手工编辑。" % pyproj.proj_version_str)
    output.append('#include "BuiltinCRSData.h"')
    output.append("")
    output.append("namespace g3dsqlite {")
    output.append("")
    output.append("\tnamespace builtin_crs {")
    output.append("")
    output.append("\t\tconst CRSEntry HorizontalCRS[] = {")
    output.append(emit_entries(horizontal))
    output.append("\t\t};")
    output.append("\t\tconst int HorizontalCRSCount = %d;" % len(horizontal))
    output.append("")
    output.append("\t\tconst CRSEntry VerticalCRS[] = {")
    output.append(emit_entries(vertical))
    output.append("\t\t};")
    output.append("\t\tconst int VerticalCRSCount = %d;" % len(vertical))
    output.append("")
    output.append("\t\tconst CRSAlias Aliases[] = {")
    for alias, code in ALIASES:
        output.append("\t\t\t{ %s, %d }," % (cpp_literal(alias), code))
    output.append("\t\t};")
    output.append("\t\tconst int AliasCount = %d;" % len(ALIASES))
    output.append("\t}")
    output.append("}")
    output.append("")

    target = os.path.join(os.path.dirname(os.path.abspath(__file__)), "BuiltinCRSData.cpp")
    with open(target, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(output))
    print("generated %s: %d horizontal, %d vertical, %d aliases" % (target, len(horizontal), len(vertical), len(ALIASES)))


if __name__ == "__main__":
    main()
