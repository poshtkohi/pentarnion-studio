#pragma once
#include "science_extended_api.h"
#include "science/fft_core.hpp"
#include <nlohmann/json.hpp>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstring>
#include <functional>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <vector>
namespace penta::science::extended {
using Json=nlohmann::json;using Complex=std::complex<double>;
struct Error:std::runtime_error {int status;Error(int s,const std::string& m):std::runtime_error(m),status(s){}};
inline void require(bool yes,const char* text){if(!yes)throw Error(PENTA_NUMERIC_ARGUMENT,text);}
inline void message(char* out,std::uint64_t capacity,const char* text){if(out&&capacity){const auto size=std::min<std::uint64_t>(capacity-1,std::strlen(text));std::memcpy(out,text,size);out[size]=0;}}
inline double finite(double x){if(!std::isfinite(x))throw Error(PENTA_NUMERIC_DOMAIN,"Scientific result is not finite binary64.");return x;}
inline std::size_t integer(const Json& options,const char* key,std::size_t fallback,std::size_t low,std::size_t high){const auto at=options.find(key);if(at==options.end())return fallback;if(at->is_boolean()&&low==0&&high==1)return at->get<bool>()?1:0;require(at->is_number_unsigned()||(at->is_number_integer()&&at->get<std::int64_t>()>=0),"Scientific count options require nonnegative integers.");const auto value=at->get<std::uint64_t>();require(value>=low&&value<=high,"Scientific count is outside its bounded range.");return static_cast<std::size_t>(value);}
inline double number(const Json& options,const char* key,double fallback){const auto at=options.find(key);if(at==options.end())return fallback;require(at->is_number(),"Scientific numeric option must be real.");return finite(at->get<double>());}
inline std::string text(const Json& options,const char* key,const std::string& fallback){const auto at=options.find(key);if(at==options.end())return fallback;require(at->is_string()&&at->get_ref<const std::string&>().size()<=128,"Scientific text option must be bounded.");return at->get<std::string>();}
struct Work {
    const penta_science_host_v2& host;std::uint64_t limit;std::atomic_uint64_t used{0};
    void check()const{if(host.cancelled&&host.cancelled(host.context))throw Error(PENTA_NUMERIC_CANCELLED,"Scientific operation cancelled.");}
    void spend(std::uint64_t count){auto before=used.load();for(;;){if(count>limit-before)throw Error(7,"Scientific native operation budget reached.");if(used.compare_exchange_weak(before,before+count))break;}check();if(host.charge){char error[1024]{};if(host.charge(host.context,count,error,sizeof(error)))throw Error(7,error[0]?error:"Scientific shared work budget reached.");}}
};
void signal(const penta_science_request_v2&,const Json&,Work&,Json&,std::vector<double>&);
void distribution(const penta_science_request_v2&,const Json&,Work&,Json&,std::vector<double>&);
void bootstrap(const penta_science_request_v2&,const Json&,Work&,Json&,std::vector<double>&);
using fft_core::radix;
using fft_core::transform;
}
