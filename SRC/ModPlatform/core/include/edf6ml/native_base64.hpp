#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
namespace edf6ml::core::base64 {
inline std::string encode(const std::vector<std::uint8_t>&in){static constexpr char t[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";std::string o;o.reserve((in.size()+2)/3*4);for(std::size_t i=0;i<in.size();i+=3){std::uint32_t v=std::uint32_t(in[i])<<16;if(i+1<in.size())v|=std::uint32_t(in[i+1])<<8;if(i+2<in.size())v|=in[i+2];o.push_back(t[(v>>18)&63]);o.push_back(t[(v>>12)&63]);o.push_back(i+1<in.size()?t[(v>>6)&63]:'=');o.push_back(i+2<in.size()?t[v&63]:'=');}return o;}
inline std::vector<std::uint8_t> decode(std::string_view s){auto val=[](char c)->int{if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='+')return 62;if(c=='/')return 63;return -1;};if(s.size()%4)throw std::runtime_error("invalid base64 length");std::vector<std::uint8_t>o;o.reserve(s.size()/4*3);for(std::size_t i=0;i<s.size();i+=4){int a=val(s[i]),b=val(s[i+1]);if(a<0||b<0)throw std::runtime_error("invalid base64");bool p2=s[i+2]=='=',p3=s[i+3]=='=';int c=p2?0:val(s[i+2]),d=p3?0:val(s[i+3]);if(c<0||d<0||(p2&&!p3)||((p2||p3)&&i+4!=s.size()))throw std::runtime_error("invalid base64 padding");std::uint32_t v=(std::uint32_t(a)<<18)|(std::uint32_t(b)<<12)|(std::uint32_t(c)<<6)|std::uint32_t(d);o.push_back(std::uint8_t(v>>16));if(!p2)o.push_back(std::uint8_t(v>>8));if(!p3)o.push_back(std::uint8_t(v));}return o;}
}
