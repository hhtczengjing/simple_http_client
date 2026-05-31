#pragma once
#include <string>
#include <sstream>
namespace nbase {
    template<typename T>
    inline std::string ConvertT2U8(const T& str) { return str; }
}
