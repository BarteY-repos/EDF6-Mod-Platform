#pragma once
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace edf6ml::core::json {
struct Value;
using Array=std::vector<Value>;
using Object=std::map<std::string,Value,std::less<>>;
struct Value {
    using Storage=std::variant<std::monostate,bool,double,std::string,Array,Object>;
    Storage v;
    Value()=default;Value(std::nullptr_t):v(std::monostate{}){}Value(bool x):v(x){}Value(double x):v(x){}Value(std::string x):v(std::move(x)){}Value(const char*x):v(std::string(x)){}Value(Array x):v(std::move(x)){}Value(Object x):v(std::move(x)){}
    bool is_null()const{return std::holds_alternative<std::monostate>(v);}bool is_bool()const{return std::holds_alternative<bool>(v);}bool is_num()const{return std::holds_alternative<double>(v);}bool is_str()const{return std::holds_alternative<std::string>(v);}bool is_array()const{return std::holds_alternative<Array>(v);}bool is_object()const{return std::holds_alternative<Object>(v);}
    const std::string& str()const{return std::get<std::string>(v);}const Array& array()const{return std::get<Array>(v);}Array& array(){return std::get<Array>(v);}const Object& object()const{return std::get<Object>(v);}Object& object(){return std::get<Object>(v);}double num()const{return std::get<double>(v);}bool boolean()const{return std::get<bool>(v);}
    Value* get(std::string_view k){if(!is_object())return nullptr;auto it=object().find(k);return it==object().end()?nullptr:&it->second;}
    const Value* get(std::string_view k)const{if(!is_object())return nullptr;auto it=object().find(k);return it==object().end()?nullptr:&it->second;}
    std::string string_or(std::string_view k,std::string def={})const{auto*p=get(k);return p&&p->is_str()?p->str():std::move(def);}bool bool_or(std::string_view k,bool def=false)const{auto*p=get(k);return p&&p->is_bool()?p->boolean():def;}double num_or(std::string_view k,double def=0)const{auto*p=get(k);return p&&p->is_num()?p->num():def;}
};

namespace detail {
inline bool valid_utf8(std::string_view s){
    std::size_t i=0;while(i<s.size()){const auto c=static_cast<unsigned char>(s[i++]);if(c<=0x7f)continue;std::uint32_t cp=0;unsigned need=0;if(c>=0xc2&&c<=0xdf){cp=c&0x1f;need=1;}else if(c>=0xe0&&c<=0xef){cp=c&0x0f;need=2;}else if(c>=0xf0&&c<=0xf4){cp=c&0x07;need=3;}else return false;if(i+need>s.size())return false;for(unsigned k=0;k<need;++k){const auto q=static_cast<unsigned char>(s[i++]);if((q&0xc0)!=0x80)return false;cp=(cp<<6)|(q&0x3f);}if((need==2&&cp<0x800)||(need==3&&cp<0x10000)||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;}return true;
}
inline void append_utf8(std::string&out,std::uint32_t cp){if(cp<=0x7f)out.push_back(char(cp));else if(cp<=0x7ff){out.push_back(char(0xc0|(cp>>6)));out.push_back(char(0x80|(cp&63)));}else if(cp<=0xffff){out.push_back(char(0xe0|(cp>>12)));out.push_back(char(0x80|((cp>>6)&63)));out.push_back(char(0x80|(cp&63)));}else{out.push_back(char(0xf0|(cp>>18)));out.push_back(char(0x80|((cp>>12)&63)));out.push_back(char(0x80|((cp>>6)&63)));out.push_back(char(0x80|(cp&63)));}}
struct Parser{
 std::string_view s;std::size_t i{};
 [[noreturn]] void fail(const char*m)const{throw std::runtime_error(std::string("JSON ")+m+" at "+std::to_string(i));}
 void ws(){while(i<s.size()&&(s[i]==' '||s[i]=='\t'||s[i]=='\r'||s[i]=='\n'))++i;}
 bool eat(char c){ws();if(i<s.size()&&s[i]==c){++i;return true;}return false;}
 std::string string(){ws();if(i>=s.size()||s[i++]!='\"')fail("expected string");std::string out;while(i<s.size()){unsigned char c=s[i++];if(c=='\"'){if(!valid_utf8(out))fail("invalid UTF-8 string");return out;}if(c<0x20)fail("control in string");if(c!='\\'){out.push_back(char(c));continue;}if(i>=s.size())fail("escape EOF");char e=s[i++];switch(e){case '\"':out.push_back('\"');break;case '\\':out.push_back('\\');break;case '/':out.push_back('/');break;case 'b':out.push_back('\b');break;case 'f':out.push_back('\f');break;case 'n':out.push_back('\n');break;case 'r':out.push_back('\r');break;case 't':out.push_back('\t');break;case 'u':{if(i+4>s.size())fail("short unicode escape");std::uint32_t cp=0;for(int k=0;k<4;++k){char h=s[i++];cp<<=4;if(h>='0'&&h<='9')cp+=h-'0';else if(h>='a'&&h<='f')cp+=h-'a'+10;else if(h>='A'&&h<='F')cp+=h-'A'+10;else fail("bad unicode escape");}if(cp>=0xd800&&cp<=0xdbff){if(i+6>s.size()||s[i]!='\\'||s[i+1]!='u')fail("missing low surrogate");i+=2;std::uint32_t lo=0;for(int k=0;k<4;++k){char h=s[i++];lo<<=4;if(h>='0'&&h<='9')lo+=h-'0';else if(h>='a'&&h<='f')lo+=h-'a'+10;else if(h>='A'&&h<='F')lo+=h-'A'+10;else fail("bad low surrogate");}if(lo<0xdc00||lo>0xdfff)fail("bad low surrogate");cp=0x10000+((cp-0xd800)<<10)+(lo-0xdc00);}else if(cp>=0xdc00&&cp<=0xdfff)fail("unpaired low surrogate");append_utf8(out,cp);break;}default:fail("bad escape");}}fail("unterminated string");}
 Value number(){ws();std::size_t st=i;if(i<s.size()&&s[i]=='-')++i;if(i>=s.size())fail("bad number");if(s[i]=='0')++i;else{if(s[i]<'1'||s[i]>'9')fail("bad number");while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;}if(i<s.size()&&s[i]=='.'){++i;if(i>=s.size()||s[i]<'0'||s[i]>'9')fail("bad fraction");while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;}if(i<s.size()&&(s[i]=='e'||s[i]=='E')){++i;if(i<s.size()&&(s[i]=='+'||s[i]=='-'))++i;if(i>=s.size()||s[i]<'0'||s[i]>'9')fail("bad exponent");while(i<s.size()&&s[i]>='0'&&s[i]<='9')++i;}std::string t(s.substr(st,i-st));char*end=nullptr;double d=std::strtod(t.c_str(),&end);if(!end||*end||!std::isfinite(d))fail("number conversion");return Value(d);}
 Value value(unsigned depth=0){if(depth>256)fail("nesting too deep");ws();if(i>=s.size())fail("unexpected EOF");char c=s[i];if(c=='\"')return Value(string());if(c=='{'){++i;Object o;ws();if(eat('}'))return Value(std::move(o));for(;;){auto k=string();if(!eat(':'))fail("expected colon");auto [it,ok]=o.emplace(std::move(k),value(depth+1));if(!ok)fail("duplicate object key");if(eat('}'))break;if(!eat(','))fail("expected comma");}return Value(std::move(o));}if(c=='['){++i;Array a;ws();if(eat(']'))return Value(std::move(a));for(;;){a.push_back(value(depth+1));if(eat(']'))break;if(!eat(','))fail("expected comma");}return Value(std::move(a));}if(s.substr(i,4)=="true"){i+=4;return Value(true);}if(s.substr(i,5)=="false"){i+=5;return Value(false);}if(s.substr(i,4)=="null"){i+=4;return Value(nullptr);}if(c=='-'||(c>='0'&&c<='9'))return number();fail("unexpected token");}
};
inline void escape(std::string&out,std::string_view s){out.push_back('"');for(unsigned char c:s){switch(c){case '"':out+="\\\"";break;case '\\':out+="\\\\";break;case '\b':out+="\\b";break;case '\f':out+="\\f";break;case '\n':out+="\\n";break;case '\r':out+="\\r";break;case '\t':out+="\\t";break;default:if(c<0x20){static const char*h="0123456789abcdef";out+="\\u00";out.push_back(h[c>>4]);out.push_back(h[c&15]);}else out.push_back(char(c));}}out.push_back('"');}
inline void dump(std::string&out,const Value&v){if(v.is_null()){out+="null";return;}if(v.is_bool()){out+=v.boolean()?"true":"false";return;}if(v.is_num()){if(!std::isfinite(v.num()))throw std::runtime_error("JSON non-finite number stringify");char b[64];auto[r,e]=std::to_chars(b,b+sizeof(b),v.num(),std::chars_format::general,17);if(e!=std::errc{})throw std::runtime_error("JSON number stringify");out.append(b,r);return;}if(v.is_str()){escape(out,v.str());return;}if(v.is_array()){out.push_back('[');bool first=true;for(const auto&x:v.array()){if(!first)out.push_back(',');first=false;dump(out,x);}out.push_back(']');return;}out.push_back('{');bool first=true;for(const auto&[k,x]:v.object()){if(!first)out.push_back(',');first=false;escape(out,k);out.push_back(':');dump(out,x);}out.push_back('}');}
}

inline int exact_int(double n,std::string_view ctx){if(!std::isfinite(n)||std::trunc(n)!=n||n<double(std::numeric_limits<int>::min())||n>double(std::numeric_limits<int>::max()))throw std::runtime_error(std::string(ctx)+": expected integral 32-bit number");return static_cast<int>(n);}
inline std::uint32_t exact_u32(double n,std::string_view ctx){if(!std::isfinite(n)||std::trunc(n)!=n||n<0||n>double(std::numeric_limits<std::uint32_t>::max()))throw std::runtime_error(std::string(ctx)+": expected integral uint32 number");return static_cast<std::uint32_t>(n);}
inline Value parse(std::string_view s){detail::Parser p{s};auto v=p.value();p.ws();if(p.i!=s.size())p.fail("trailing data");return v;}
inline std::string canonical(const Value&v){std::string out;detail::dump(out,v);return out;}
}
