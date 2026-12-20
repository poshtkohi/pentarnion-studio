#pragma once

#include <complex>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace penta::algebra::special_math {

// Numeric functions take one algebra argument z and zero or more real
// parameters. The language puts parameters first, except the Jacobi names
// (whose established syntax is jacobisn(z,m), etc.).
enum class Function {
    Gamma, ReciprocalGamma, LogGamma, Digamma, Zeta, HurwitzZeta,
    Erf, Erfc, Erfi, Erfcx, SinPi, CosPi, SincPi, FresnelS, FresnelC,
    AiryAi, AiryBi, BesselJ, BesselY, BesselI, BesselK,
    Hyper0F1, Hyper1F1, Hyper2F1, TricomiU, Dilog, Beta,
    GammaP, GammaQ, BetaI, EllipticK, EllipticE, EllipticF, EllipticEInc,
    JacobiSn, JacobiCn, JacobiDn, Legendre, ChebyshevT, ChebyshevU, Hermite, Laguerre
};

struct Descriptor {
    std::string_view name;
    Function operation;
    std::size_t parameters;
};

inline constexpr Descriptor functions[]{
    {"gamma",Function::Gamma,0},{"rgamma",Function::ReciprocalGamma,0},
    {"loggamma",Function::LogGamma,0},{"digamma",Function::Digamma,0},
    {"zeta",Function::Zeta,0},{"hurwitzzeta",Function::HurwitzZeta,1},
    {"erf",Function::Erf,0},{"erfc",Function::Erfc,0},{"erfi",Function::Erfi,0},
    {"erfcx",Function::Erfcx,0},{"sinpi",Function::SinPi,0},{"cospi",Function::CosPi,0},
    {"sincpi",Function::SincPi,0},{"fresnels",Function::FresnelS,0},
    {"fresnelc",Function::FresnelC,0},{"airyai",Function::AiryAi,0},
    {"airybi",Function::AiryBi,0},{"besselj",Function::BesselJ,1},
    {"bessely",Function::BesselY,1},{"besseli",Function::BesselI,1},
    {"besselk",Function::BesselK,1},{"hypergeometric0f1",Function::Hyper0F1,1},
    {"hypergeometric1f1",Function::Hyper1F1,2},{"hypergeometric2f1",Function::Hyper2F1,3},
    {"tricomi",Function::TricomiU,2},{"dilog",Function::Dilog,0},
    {"beta",Function::Beta,1},{"gammainc",Function::GammaP,1},
    {"gammaincc",Function::GammaQ,1},{"betainc",Function::BetaI,2},
    {"ellipk",Function::EllipticK,0},{"ellipe",Function::EllipticE,0},
    {"ellipf",Function::EllipticF,1},{"ellipeinc",Function::EllipticEInc,1},
    {"jacobisn",Function::JacobiSn,1},{"jacobicn",Function::JacobiCn,1},
    {"jacobidn",Function::JacobiDn,1},{"legendre",Function::Legendre,1},
    {"chebyshevt",Function::ChebyshevT,1},{"chebyshevu",Function::ChebyshevU,1},
    {"hermite",Function::Hermite,1},{"laguerre",Function::Laguerre,1},
    {"hurwitz_zeta",Function::HurwitzZeta,1},{"fresnel_s",Function::FresnelS,0},
    {"fresnel_c",Function::FresnelC,0},{"airy_ai",Function::AiryAi,0},
    {"airy_bi",Function::AiryBi,0},{"bessel_j",Function::BesselJ,1},
    {"bessel_y",Function::BesselY,1},{"bessel_i",Function::BesselI,1},
    {"bessel_k",Function::BesselK,1},{"hypergeometric_0f1",Function::Hyper0F1,1},
    {"hypergeometric_1f1",Function::Hyper1F1,2},{"hypergeometric_2f1",Function::Hyper2F1,3},
    {"tricomi_u",Function::TricomiU,2}
};

constexpr const Descriptor* find(std::string_view name) {
    for (const auto& function : functions)
        if (function.name == name) return &function;
    return nullptr;
}

constexpr bool hasFunction(std::string_view name) { return find(name) != nullptr; }
constexpr std::optional<std::size_t> parameterCount(std::string_view name) {
    if (const auto* function = find(name)) return function->parameters;
    return {};
}
constexpr bool argumentFirst(std::string_view name) {
    return name == "jacobisn" || name == "jacobicn" || name == "jacobidn";
}

[[nodiscard]] bool hasComplexProvider() noexcept;
[[nodiscard]] std::complex<double> evaluate(std::string_view name, std::complex<double> argument,
                                          std::span<const double> parameters = {});
[[nodiscard]] double evaluateReal(std::string_view name, double argument,
                                  std::span<const double> parameters = {});

// Analytic first derivative with respect to the argument, holding all real
// parameters fixed. Throws if a derivative needs an unavailable provider.
[[nodiscard]] std::complex<double> derivative(std::string_view name, std::complex<double> argument,
                                            std::span<const double> parameters = {});

} // namespace penta::algebra::special_math
