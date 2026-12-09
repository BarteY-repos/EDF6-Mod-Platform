#pragma once
#include <cstdint>
#include <stdexcept>
#include <vector>
#include "edf6ml/native_sgo.hpp"
#include "edf6ml/native_dsgo.hpp"
namespace edf6ml::core::codec {
enum class Kind{SGO,DSGO};
struct Semantic {Kind kind;json::Value value;};
inline Kind detect(const std::vector<std::uint8_t>&b){if(b.size()<4)throw std::runtime_error("semantic resource too short");if((b[0]=='D'&&b[1]=='S'&&b[2]=='G'&&b[3]=='O')||(b[0]=='O'&&b[1]=='G'&&b[2]=='S'&&b[3]=='D'))return Kind::DSGO;if((b[0]=='S'&&b[1]=='G'&&b[2]=='O'&&b[3]==0)||(b[0]==0&&b[1]=='O'&&b[2]=='G'&&b[3]=='S'))return Kind::SGO;throw std::runtime_error("not an SGO/DSGO resource");}
inline Semantic decode(const std::vector<std::uint8_t>&b){auto k=detect(b);return {k,k==Kind::SGO?sgo::to_json(sgo::decode(b)):dsgo::to_json(dsgo::decode(b))};}
inline std::vector<std::uint8_t> encode(Kind k,const json::Value&v){return k==Kind::SGO?sgo::encode(sgo::from_json(v)):dsgo::encode(dsgo::from_json(v));}
}
