#include <geo3dml/Utils.h>
#include <algorithm>
#include <cmath>
#include <cctype>

bool geo3dml::IsZero(double v) {
    return std::fabs(v) <= 1e-6;
}

bool geo3dml::IsTrue(const std::string& s) {
    if (IsiEqual(s, "1")) {
        return true;
    } else if (IsiEqual(s, "true")) {
        return true;
    } else if (IsiEqual(s, "yes")) {
        return true;
    } else if (IsiEqual(s, "t")) {
        return true;
    } else {
        return IsiEqual(s, "y");
    }
}

namespace {
    bool charCmp(char c1, char c2) {
        if (c1 == c2) {
            return true;
        }
        return std::tolower(static_cast<unsigned char>(c1)) == std::tolower(static_cast<unsigned char>(c2));
    }
}

bool geo3dml::IsiEqual(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    return std::equal(a.cbegin(), a.cend(), b.cbegin(), &charCmp);
}
