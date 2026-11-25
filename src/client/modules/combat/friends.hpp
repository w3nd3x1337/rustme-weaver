#pragma once
#include <string>
#include <vector>
#include <algorithm>
namespace client_gui::friends {
inline std::vector<std::string> names;
inline bool filter=true;
inline std::string normalize(std::string name){for(char& c:name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');return name;}
inline bool contains(const std::string& name){auto key=normalize(name);return !key.empty()&&std::any_of(names.begin(),names.end(),[&](const auto& x){return normalize(x)==key;});}
inline bool add(std::string name){auto a=name.find_first_not_of(" \t\r\n"),b=name.find_last_not_of(" \t\r\n");if(a==std::string::npos)return false;name=name.substr(a,b-a+1);if(name.size()>32||names.size()>=256||contains(name))return false;for(unsigned char c:name)if(c<33||c==127)return false;names.push_back(name);return true;}
}
