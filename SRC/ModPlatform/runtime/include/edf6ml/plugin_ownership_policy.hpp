#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::pluginownership {
inline std::string basename_key(std::string_view path){
    const auto cut=path.find_last_of("/\\");auto name=cut==std::string_view::npos?path:path.substr(cut+1);std::string out;out.reserve(name.size());
    for(char c:name){if(c>='A'&&c<='Z')c=char(c+('a'-'A'));out.push_back(c);}return out;
}
inline bool unsupported_standalone_owner(std::string_view path){
    const auto k=basename_key(path);
    if(k=="mppp.dll")return true;
    return k.size()>=13&&k.rfind("mppp_safe",0)==0&&k.ends_with(".dll");
}
inline bool validate_global_dlls(const std::vector<std::string>& names,std::string* error=nullptr){
    for(const auto& n:names){
        if(unsupported_standalone_owner(n)){
            if(error)*error="unsupported standalone hook owner: "+basename_key(n);
            return false;
        }
    }
    return true;
}
}
