#include "runtime/interpreter.hpp"
#include "language/lexer.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
std::size_t checks = 0;
void execute(const std::string& source, const penta::runtime::ExecutionOptions& options,
             bool expected = true) {
    ++checks;
    const auto result = penta::runtime::execute(source, {}, options);
    if (result.ok() == expected) return;
    for (const auto& d : result.analysis.diagnostics)
        std::cerr << d.code << ": " << d.message << '\n';
    for (const auto& d : result.runtimeDiagnostics)
        std::cerr << d.code << ": " << d.message << '\n';
    throw std::runtime_error("Unexpected checked signal result: " + source);
}
} // namespace

int main(int argc, char** argv) {
    penta::runtime::ExecutionOptions settings;
    settings.dataDirectory = std::filesystem::temp_directory_path() /
        ("penta-signal-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(settings.dataDirectory);
    settings.odeCacheDirectory = settings.dataDirectory / "native";
    settings.maxOperations = 100000000;
    if (argc > 1) settings.numericModuleDirectory = std::filesystem::absolute(argv[1]);
    try {
        for (const auto* builtin : {"fir1","cheby1","cheby2","ellip","iirnotch","iirpeak",
                                    "freqz","impz","resample","decimate","fft2","ifft2",
                                    "fftn","ifftn","dwt","idwt","wavedec","waverec"}) {
            const auto tokens=penta::language::lex(builtin);
            ++checks;
            if (tokens.tokens.empty()||tokens.tokens.front().kind!=penta::language::TokenKind::Builtin)
                throw std::runtime_error(std::string("Missing Signal Processing syntax highlighting: ")+builtin);
        }
        execute(R"PENTA(
record f=fir1(256,0.25);
record first=filterstate(f.b,f.a,[1,0]);
record next=filterstate(f.b,f.a,[0,0],options(initial_state=first.final_state));
assert(numel(first.final_state)==256);
assert(abs(first.values(1)-f.b(1))<1e-14);
assert(abs(next.values(1)-f.b(3))<1e-14);
matrix response=impz(f.b,f.a,4);
assert(abs(response(4)-f.b(4))<1e-14);
record band=butter(3,[0.2,0.5],options(type="bandpass"));
assert(numel(band.a)==7);
record F=freqz(band.b,band.a,[0.0,1.0]);
assert(norm(F.magnitude)<1e-10);
record E=ellip(4,1,40,0.25);
record R=freqz(E.b,E.a,[0.0,0.25,0.75]);
real ripple=10^(-1.0/20);
assert(abs(R.magnitude(1)-ripple)<1e-8);
assert(abs(R.magnitude(2)-ripple)<1e-8);
assert(R.magnitude(3)<=0.01000001);
)PENTA", settings);
        execute(R"PENTA(
algebra L=builtin_algebra("lie_so3");
record a=filterstate(2,1,[L.x,L.y]);
record b=filterstate(2,1,[L.z,L.x],options(initial_state=a.final_state));
assert(algebra_norm(b.values(1)-2*L.z)<1e-12);
assert(numel(a.final_state)==0);
record c=filterstate([0.5,0.5],1,[L.x,L.y]);
record d=filterstate([0.5,0.5],1,[L.z,L.x],options(initial_state=c.final_state));
assert(algebra_norm(d.values(1)-(L.y+L.z)/2)<1e-12);
matrix<L,1,8> vector_data=[L.x,L.x,L.x,L.x,L.x,L.x,L.x,L.x];
record low=butter(2,0.25);
matrix<L,1,8> zero_phase=filtfilt(low.b,low.a,vector_data);
assert(algebra_norm(zero_phase(8)-L.x)<1e-10);
matrix<L,3,1> expanded=resample(L.y,3,1);
assert(algebra_norm(expanded(3)-L.y)<1e-10);
complex z=complex(2,4);
record block1=filterstate([0.5,0.5],1,z);
record block2=filterstate([0.5,0.5],1,z,options(initial_state=block1.final_state));
assert(abs(coeff(block2.values(1),0)-2)<1e-12 && abs(coeff(block2.values(1),1)-4)<1e-12);
)PENTA", settings);
        execute(R"PENTA(
matrix A=[1,2,3;4,5,6];
record F=fft2(A,3,4);
record B=ifft2(F);
matrix expected=[1,2,3,0;4,5,6,0;0,0,0,0];
assert(norm(B.real-expected,"fro")<1e-12 && norm(B.imag,"fro")<1e-12);
tensor<real,2,3,2> T=tensor([1,2,3,4,5,6,7,8,9,10,11,12],[2,3,2]);
record Z=fftn(T);
assert(abs(Z.real(1,1,1)-78)<1e-10);
record V=ifftn(Z);
assert(abs(V.real(2,3,2)-12)<1e-10 && abs(V.imag(2,3,2))<1e-10);
algebra L=builtin_algebra("lie_so3");
matrix<L,2,2> field=[L.x,L.y;L.z,L.x];
record P=fft(field,options(axis=1,nfft=3));
record Q=ifft(P,options(axis=1));
assert(algebra_norm(Q.real(2,1)-L.z)<1e-12);
assert(algebra_norm(Q.real(3,1))<1e-12);
record H=fft2(field);
record J=ifft2(H);
assert(algebra_norm(J.real(2,2)-L.x)<1e-12);
tensor<complex,2> complex_data=tensor([1,2;3,4],[2],"complex");
record C=fftn(complex_data);
record D=ifftn(C);
assert(abs(D.real(1)-1)<1e-12 && abs(D.imag(1)-2)<1e-12);
)PENTA", settings);
        execute(R"PENTA(
algebra Cl=builtin_algebra("clifford",options(p=3,q=0));
record W=wavedec([Cl.e1,Cl.e2,Cl.e3,Cl.e1,Cl.e2,Cl.e3,Cl.e1,Cl.e2,Cl.e3],2,"db2",options(boundary="zero"));
matrix<Cl,1,9> restored=waverec(W);
assert(algebra_norm(restored(3)-Cl.e3)<1e-10);
assert(algebra_norm(restored(9)-Cl.e3)<1e-10);
record row=wavedec([1,2,3,4,5],1,"haar");
matrix rr=waverec(row);
assert(size(rr,1)==1 && size(rr,2)==5);
)PENTA", settings);
        execute(R"PENTA(
ode complex_rotation(t,complex z;real omega){z'=omega*(complex(0,1)*z);}
solution s=odesolve(complex_rotation,z=complex(1),omega=2.0,t0=0,t1=0.5,sample_step=0.1,rtol=1e-10,atol=1e-12,jacobian="analytic");
record S=fft(s.z);
matrix M=S.magnitude;
record B=ifft(S);
assert(numel(M)==numel(B.real));
assert(abs(B.real(1)-1)<1e-9 && abs(B.imag(1))<1e-9);
)PENTA", settings);
        // Invalid arguments must fail through normal checked execution.
        execute("record bad=fft([1,2],\"linear\");", settings, false);
        execute("record bad=butter(2,[0.7,0.2],options(type=\"bandpass\"));", settings, false);
        execute("record bad=cheby1(2,-1,0.3);", settings, false);
        execute("matrix bad=resample([1,2],0,1);", settings, false);
        execute("matrix bad=decimate([1,2],2,options(half_width=1));", settings, false);
        execute("record bad=fft2([1,2],0,3);", settings, false);
        execute("record bad=fftn([1,2],[2,2,2]);", settings, false);
        execute("record bad=dwt([1,2,3,4],\"unsupported_wavelet\");", settings, false);
        execute("record w=wavedec([1,2,3,4,5,6,7,8],2); matrix x=idwt(w);", settings, false);
        execute("algebra L=builtin_algebra(\"lie_so3\"); record a=filterstate([1,2],1,[L.x,L.y],options(initial_state=[1]));", settings, false);
        std::cout << "Signal Processing language checks passed: " << checks << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::error_code ignored;
    std::filesystem::remove_all(settings.dataDirectory, ignored);
    return 0;
}
