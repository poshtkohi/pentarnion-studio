#pragma once
#include <string_view>

namespace penta::native_functions::detail {
// Embedded in native value callbacks only when the body uses a special function.
// The host evaluates checked binary64 inputs using the same provider as scripts.
inline constexpr std::string_view specialCallbackSupport = R"PENTA_SPECIAL(
struct ExtendedSpecialCallbackHost {
    CallbackHost common;
    int(*special)(void*,const char*,std::uint32_t,const char*,const double*,std::size_t,
        const double*,std::size_t,const double*,double*,double*,char*,std::size_t);
};
template<class S, std::size_t N, std::size_t M>
std::array<S,N> host_special_function(const CallbackHost* host, const char* name,
        unsigned kind, const char* algebraHash, const std::array<S,M>& parameters,
        const std::array<S,N>& argument) {
    std::array<double,M> parameterValues{};
    std::array<double,N> argumentValues{}, direction{}, values{}, derivatives{};
    bool dependent=false;
    for (std::size_t k=0;k<M;++k) {
        if (parameters[k].dependent)
            throw std::domain_error("Special-function parameter derivatives require a supported explicit symbolic derivative.");
        parameterValues[k]=binary64(parameters[k].v);
    }
    for (std::size_t k=0;k<N;++k) {
        if (argument[k].y!=0 || argument[k].xy!=0)
            throw std::domain_error("Automatic second derivatives of native special functions are unsupported.");
        dependent=dependent||argument[k].dependent;
        argumentValues[k]=binary64(argument[k].v);
        direction[k]=binary64(argument[k].x);
    }
    char error[1024]{};
    const auto* extended=reinterpret_cast<const ExtendedSpecialCallbackHost*>(host);
    if (!host || host->abi!=1 || !extended->special)
        throw std::runtime_error("Native special-function host provider is unavailable.");
    const auto status=extended->special(host->context,name,kind,algebraHash,
        parameterValues.data(),M,argumentValues.data(),N,
        dependent?direction.data():nullptr,values.data(),derivatives.data(),error,sizeof(error));
    if (status==1) throw std::domain_error(error[0]?error:"Special-function mathematical domain error.");
    if (status!=0) throw std::runtime_error(error[0]?error:"Native special-function provider failed.");
    std::array<S,N> result{};
    for (std::size_t k=0;k<N;++k) {
        result[k]=S(values[k]);
        result[k].dependent=dependent;
        if (dependent) result[k].x=checked(derivatives[k]);
    }
    return result;
}
)PENTA_SPECIAL";
}
