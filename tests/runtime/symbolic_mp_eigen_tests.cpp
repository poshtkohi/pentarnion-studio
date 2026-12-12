#include "symbolic_core.hpp"
#include <nlohmann/json.hpp>

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::symbolic::core;
using Json=nlohmann::json;

void expect(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
}

Matrix matrix(ScalarContext& c,std::initializer_list<std::initializer_list<const char*>> rows) {
    Matrix result;
    for(const auto& row:rows) {
        result.emplace_back();
        for(const auto* entry:row) result.back().push_back(c.parse(entry));
    }
    return result;
}

Expr point(ScalarContext& c,const Json& source) { return c.parse(source.get<std::string>()); }

double evaluate(ScalarContext& c,const Expr& value) {
    return c.numeric(c.evaluatePoint({value},150).front()).real();
}

void verify(ScalarContext& c,const Matrix& a,const Json& report,double tolerance) {
    const auto n=a.size();
    const auto& lambda=report.at("entries");
    const auto& vectors=report.at("vectors");
    const auto& q=vectors.at("entries");
    expect(report.at("verification")=="numerical_residual_checked"&&report.at("outcome")=="diagonalized",
           "Jacobi did not resolve within the independently checked precision");
    expect(lambda.size()==n&&report.at("columns")==1&&vectors.at("rows")==n&&
           vectors.at("columns")==n&&q.size()==n*n,"wrong eigenvector or eigenvalue shapes");
    expect(evaluate(c,point(c,report.at("relative_residual_inf")))<tolerance&&
           evaluate(c,point(c,report.at("orthogonality_defect_inf")))<tolerance,"wrong spectral diagnostics");
    for(std::size_t i=0;i<n;++i) for(std::size_t j=0;j<n;++j) {
        auto residual=c.neg(c.mul(point(c,lambda[j]),point(c,q[i*n+j])));
        auto gram=c.integer(i==j?-1:0);
        for(std::size_t k=0;k<n;++k) {
            residual=c.add(residual,c.mul(a[i][k],point(c,q[k*n+j])));
            gram=c.add(gram,c.mul(point(c,q[k*n+i]),point(c,q[k*n+j])));
        }
        expect(std::abs(evaluate(c,residual))<tolerance,"independent eigenpair residual exceeded tolerance");
        expect(std::abs(evaluate(c,gram))<tolerance,"independent eigenvector Gram check failed");
    }
}

void run() {
    bool cancelled=false;
    ScalarContext c(false,[&](std::size_t){if(cancelled) throw Error(6,"cancelled");});
    const auto base=matrix(c,{{"2","1"},{"1","2"}});
    const auto ordinary=c.solveMpSymmetricEigen(base,80);
    verify(c,base,ordinary,1e-76);
    expect(evaluate(c,point(c,ordinary["entries"][0]))==1&&evaluate(c,point(c,ordinary["entries"][1]))==3,
           "sorted spectrum differs from the closed-form result");
    const auto dense=matrix(c,{{"2","1/3","-2"},{"1/3","2","3"},{"-2","3","1"}});
    verify(c,dense,c.solveMpSymmetricEigen(dense,80),1e-76);
    const auto zero=matrix(c,{{"0","0"},{"0","0"}});
    verify(c,zero,c.solveMpSymmetricEigen(zero,60),1e-56);
    const auto one=matrix(c,{{"-5/7"}});
    verify(c,one,c.solveMpSymmetricEigen(one,70),1e-66);
    const auto tiny=matrix(c,{{"2e-200","1e-200"},{"1e-200","2e-200"}});
    verify(c,tiny,c.solveMpSymmetricEigen(tiny,80),1e-76);

    const auto clustered=matrix(c,{{"1","1e-60"},{"1e-60","1"}});
    const auto low=c.solveMpSymmetricEigen(clustered,30);
    const auto high=c.solveMpSymmetricEigen(clustered,100);
    const auto gap=[&](const Json& result) {
        return evaluate(c,c.sub(point(c,result["entries"][1]),point(c,result["entries"][0])));
    };
    expect(gap(low)==0&&std::abs(gap(high)/2e-60-1)<1e-14,"MPFR precision refinement did not resolve the gap");
    verify(c,clustered,high,1e-95);

    const auto rejects=[&](const Matrix& input,unsigned digits,int status) {
        try { (void)c.solveMpSymmetricEigen(input,digits); }
        catch(const Error& error) { return error.status==status; }
        return false;
    };
    expect(rejects({},50,1)&&rejects(matrix(c,{{"1","0","0"},{"0","1","0"}}),80,1)&&
           rejects(matrix(c,{{"2","1"},{"1+1e-160","2"}}),40,1)&&
           rejects(matrix(c,{{"x"}}),50,1)&&rejects(base,1,1),"invalid spectral inputs were accepted");
    cancelled=true;
    expect(rejects(base,50,6),"kernel did not propagate cancellation");
}
}

int main() {
    try {
        run();
        std::cout<<"Verified MPFR symmetric eigenanalysis with independent eigenpair residuals.\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}