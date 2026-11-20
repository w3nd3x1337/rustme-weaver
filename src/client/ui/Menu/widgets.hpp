#pragma once
#include <initializer_list>
namespace client_gui::widgets {
bool checkbox(const char*,bool&,float);
bool slider(const char*,float&,float,float,float,int decimals=1);
bool choice(const char*,int&,bool&,std::initializer_list<const char*>,float);
bool bind_row(const char*,const char*,float);
}
