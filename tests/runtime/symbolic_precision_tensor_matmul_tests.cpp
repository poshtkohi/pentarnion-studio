#include "symbolic_core.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>

namespace {
using namespace penta::symbolic::core;

void check(bool condition,const char* description) {
    if(!condition)throw std::runtime_error(description);
}

template<class Callable>
void expectError(Callable operation,int code) {
    try{ operation(); }
    catch(const Error& failure){ check(failure.status==code,"Unexpected precision tensor matmul diagnosis"); return; }
    throw std::runtime_error("Expected precision tensor matmul refusal");
}

std::vector<Expr> parse(ScalarContext& c,std::initializer_list<const char*> values) {
    std::vector<Expr> result;
    for(const auto* source:values)result.push_back(c.parse(source));
    return result;
}

void weightedReductions() {
    ScalarContext c(true);
    const auto data=parse(c,{"1+I","3-I","2","4"});
    const auto weights=parse(c,{"1","3"});
    const auto means=c.precisionTensorMatmul(data,c.normalizedTensorWeights(weights,2),2,2,1,0,"nearest_even",false);
    check(c.comparePrecisionScalars(means[0],c.parse("7/4+I/4"))==0&&
          c.comparePrecisionScalars(means[1],c.parse("15/4-I/4"))==0,
          "Weighted Gaussian means lost their exact coordinates or group ordering.");
    const auto exact=c.precisionTensorMoment(data,2,2,0,"nearest_even",false,2,weights);
    check(c.compareExactRationals(exact[0],c.parse("3/8"))==0&&
          c.compareExactRationals(exact[1],c.parse("3/8"))==0,
          "Weighted variance must use the Gaussian squared distance.");
    expectError([&]{c.normalizedTensorWeights(parse(c,{"0","0"}),2);},1);
    expectError([&]{c.normalizedTensorWeights(parse(c,{"-1","3"}),2);},1);
    expectError([&]{c.normalizedTensorWeights(parse(c,{"1","I"}),2);},1);
#ifdef PENTA_HAVE_MPFR
    ScalarContext real;
    const auto third=real.normalizedTensorWeights(parse(real,{"1","1","1"}),3);
    const auto constant=real.precisionTensorMatmul(parse(real,{"1","1","1"}),third,1,3,1,2,"down",false,false,true);
    check(real.comparePrecisionScalars(constant.front(),real.parse("1"))==0,
          "Directed rounding of normalized weights changed a constant input.");
#endif
#if defined(PENTA_HAVE_MPFR) && defined(PENTA_HAVE_MPC)
    const auto point=c.precisionTensorMoment(data,2,2,95,"nearest_even",false,2,weights);
    check(c.comparePrecisionScalars(point[1],c.parse("3/8"))==0,
          "MPC weighted variance did not retain the real and imaginary contributions.");
#endif
}

void exactProducts() {
    ScalarContext c;
    const auto left=parse(c,{"1","4","2","5","3","6"});
    const auto right=parse(c,{"7","8","9","1","0","2"});
    const auto out=c.precisionTensorMatmul(left,right,2,3,2,0,"nearest_even",true);
    const auto target=parse(c,{"50","122","7","16"});
    check(out.size()==target.size(),"Wrong precision tensor result size");
    for(std::size_t i=0;i<out.size();++i)check(c.equal(out[i],target[i]),"Exact column-major contraction failed");

    const auto mixed=c.precisionTensorMatmul(parse(c,{"2^100","3"}),parse(c,{"1/3","1/7"}),1,2,1,0,"nearest_even",false);
    check(c.equal(mixed.front(),c.parse("2^100/3+3/7")),"Rational contraction lost exact integer coefficients");
    const auto mean=c.precisionTensorMatmul(parse(c,{"2^100","3"}),parse(c,{"1","1"}),
        1,2,1,0,"nearest_even",false,true);
    check(c.equal(mean.front(),c.parse("(2^100+3)/2")),"Exact tensor mean lost its rational divisor");
    expectError([&]{c.precisionTensorMatmul(left,right,2,3,2,0,"nearest_even",true,true);},1);
    expectError([&]{c.precisionTensorMatmul(left,right,2,4,2,0,"nearest_even",true);},1);
    expectError([&]{c.precisionTensorMatmul(parse(c,{"1/3"}),parse(c,{"1"}),1,1,1,0,"nearest_even",true);},1);

    const std::vector<Expr> large(4096,c.parse("1"));
    expectError([&]{c.precisionTensorMatmul(large,large,64,64,64,0,"nearest_even",true);},7);
    bool stop=false;
    ScalarContext cancelled(false,[&](std::size_t){if(stop)throw Error(6,"cancelled precision contraction");});
    const auto a=parse(cancelled,{"1"}),b=parse(cancelled,{"1"});
    stop=true;
    expectError([&]{cancelled.precisionTensorMatmul(a,b,1,1,1,0,"nearest_even",true);},6);
}

void orderStatistics() {
    ScalarContext c;
    const auto input=parse(c,{"2^100+3","-3","2^100","2","2^100+9","-1","2^100+1","5"});
    const auto quarter=c.precisionTensorOrderStatistic(input,2,4,0,"nearest_even","quantile",c.parse("1/4"));
    check(c.equal(quarter.at(0),c.parse("2^100+3/4"))&&c.equal(quarter.at(1),c.parse("-3/2")),
          "Grouped order statistics lost exact interpolation or tensor ordering.");
    const auto span=c.precisionTensorOrderStatistic(input,2,4,0,"nearest_even","range",c.integer(0));
    check(c.equal(span.at(0),c.parse("9"))&&c.equal(span.at(1),c.parse("8")),"Tensor ranges shifted groups.");
    expectError([&]{c.precisionTensorOrderStatistic(input,2,4,0,"nearest_even","quantile",c.parse("3/2"));},1);
#ifdef PENTA_HAVE_MPFR
    const auto exactPoints=parse(c,{"0","1"});
    const auto lower=c.precisionTensorOrderStatistic(exactPoints,1,2,50,"down","quantile",c.parse("1/3"));
    const auto upper=c.precisionTensorOrderStatistic(exactPoints,1,2,50,"up","quantile",c.parse("1/3"));
    check(c.comparePrecisionScalars(lower.front(),c.parse("1/3"))<0&&
          c.comparePrecisionScalars(upper.front(),c.parse("1/3"))>0,
          "Quantile interpolation did not honor directed rounding.");
#endif
    ScalarContext complex(true);
    expectError([&]{complex.precisionTensorOrderStatistic(parse(complex,{"I"}),1,1,50,
        "nearest_even","quantile",complex.integer(0));},1);
}

void exactGaussianTensors() {
    ScalarContext c(true);
    const auto result=c.precisionTensorMatmul(parse(c,{"1+I","1-I"}),parse(c,{"1","-1"}),
        1,2,1,0,"nearest_even",false);
    check(c.equalGaussian(result.front(),c.parse("2*I")),"Exact complex contraction incorrectly conjugated a cell");
    const auto entries=parse(c,{"1+I","3-I","2","4+2*I"});
    const auto covariance=c.precisionTensorCovariance(entries,2,2,0,"nearest_even",false);
    const auto expected=parse(c,{"2","-2*I","2*I","2"});
    for(std::size_t i=0;i<expected.size();++i)
        check(c.equalGaussian(covariance.at(i),expected[i]),"Exact Gaussian covariance was not Hermitian.");
    const auto radial=c.precisionTensorMoment(parse(c,{"1+I","3-3*I"}),1,2,0,"nearest_even",false,4);
    check(c.equal(radial.front(),c.parse("25")),"An exact fourth radial moment lost rationality.");
    const auto symmetry=c.precisionTensorSymmetry(entries,{2,2},0,1,false,0,"nearest_even");
    check(c.equalGaussian(symmetry[1],c.parse("(5-I)/2"))&&c.equalGaussian(symmetry[1],symmetry[2]),
          "Exact Gaussian symmetry changed the imaginary sign.");
}

void tensorSymmetry() {
    ScalarContext c;
    const auto input=parse(c,{"1","2","3","4","5","6","9","8","7","0","-1","12"});
    const std::vector<std::size_t> shape{2,3,2};
    const auto symmetric=c.precisionTensorSymmetry(input,shape,0,2,false,0,"nearest_even");
    const auto alternating=c.precisionTensorSymmetry(input,shape,0,2,true,0,"nearest_even");
    check(c.equal(symmetric[1],c.parse("11/2"))&&c.equal(symmetric[6],c.parse("11/2"))&&
          c.equal(alternating[1],c.parse("-7/2"))&&c.equal(alternating[6],c.parse("7/2")),
          "Axis-pair symmetry did not exchange nonadjacent axes in column-major order.");
    const auto evenAgain=c.precisionTensorSymmetry(symmetric,shape,2,0,false,0,"nearest_even");
    const auto oddAgain=c.precisionTensorSymmetry(alternating,shape,2,0,true,0,"nearest_even");
    for(std::size_t i=0;i<input.size();++i)
        check(c.equal(c.add(symmetric[i],alternating[i]),input[i])&&
              c.equal(symmetric[i],evenAgain[i])&&c.equal(alternating[i],oddAgain[i]),
              "Exact symmetry projections did not decompose the original tensor or were not idempotent.");
    check(c.equal(alternating[0],c.parse("0"))&&c.equal(alternating[11],c.parse("0")),
          "An alternating diagonal must be zero.");
    expectError([&]{c.precisionTensorSymmetry(input,shape,0,0,false,0,"nearest_even");},1);
    expectError([&]{c.precisionTensorSymmetry(input,shape,0,1,false,0,"nearest_even");},1);
    expectError([&]{c.precisionTensorSymmetry(input,{2,2},0,1,false,0,"nearest_even");},1);
    bool stop=false;
    ScalarContext cancelled(false,[&](std::size_t){if(stop)throw Error(6,"cancelled symmetry projection");});
    const auto one=parse(cancelled,{"1"});
    stop=true;
    expectError([&]{cancelled.precisionTensorSymmetry(one,{1,1},0,1,false,0,"nearest_even");},6);
}

void exactCovariance() {
    ScalarContext c;
    const auto samples=parse(c,{"2^100","2^100+1","2^100+2","1","3","5"});
    const auto population=c.precisionTensorCovariance(samples,3,2,0,"nearest_even",false);
    const auto sample=c.precisionTensorCovariance(samples,3,2,0,"nearest_even",true);
    const auto exactPopulation=parse(c,{"2/3","4/3","4/3","8/3"});
    const auto exactSample=parse(c,{"1","2","2","4"});
    for(std::size_t i=0;i<4;++i)
        check(c.equal(population.at(i),exactPopulation[i])&&c.equal(sample.at(i),exactSample[i]),
              "Exact covariance failed to retain large offsets or normalize the sample.");
    expectError([&]{c.precisionTensorCovariance(parse(c,{"1"}),1,1,0,"nearest_even",true);},1);
    const auto singleton=c.precisionTensorCovariance(parse(c,{"2^100","-1"}),1,2,0,"nearest_even",false);
    for(const auto& entry:singleton)check(c.equal(entry,c.parse("0")),"Singleton population covariance must be zero.");
}

void exactHigherMoments() {
    ScalarContext c;
    const auto sample=parse(c,{"2^100","2^100+1","2^100+5"});
    const auto third=c.precisionTensorMoment(sample,1,3,0,"nearest_even",false,3);
    const auto fourth=c.precisionTensorMoment(sample,1,3,0,"nearest_even",false,4);
    const auto eighth=c.precisionTensorMoment(sample,1,3,0,"nearest_even",false,8);
    check(c.equal(third.at(0),c.parse("6"))&&c.equal(fourth.at(0),c.parse("98/3"))&&
          c.equal(eighth.at(0),c.parse("6818/3")),"Precision tensor moments lost high-order powers or exact normalization.");
    expectError([&]{c.precisionTensorMoment(sample,1,3,0,"nearest_even",false,9);},1);
}

void exactVariance() {
    ScalarContext c;
    const auto input=parse(c,{"2^100","1/3","2^100+1","2/3","2^100+2","1"});
    const auto population=c.precisionTensorMoment(input,2,3,0,"nearest_even",false);
    const auto sample=c.precisionTensorMoment(input,2,3,0,"nearest_even",true);
    check(c.equal(population[0],c.parse("2/3"))&&c.equal(population[1],c.parse("2/27"))&&
          c.equal(sample[0],c.parse("1"))&&c.equal(sample[1],c.parse("1/9")),
          "Exact variance did not retain large offsets, group order or sample normalization.");
    check(c.equal(c.precisionTensorMoment(parse(c,{"2^100"}),1,1,0,"nearest_even",false)[0],c.parse("0")),
          "A one-entry population has variance zero.");
    expectError([&]{c.precisionTensorMoment(parse(c,{"1"}),1,1,0,"nearest_even",true);},1);
}

#ifdef PENTA_HAVE_MPFR
void pointProducts() {
    ScalarContext c;
    const auto left=parse(c,{"1e60","1","-1e60"}),right=parse(c,{"1","1","1"});
    const auto projection=c.precisionTensorSymmetry(parse(c,{"1","2/3","-1/7","4"}),
        {2,2},0,1,true,4,"up");
    const auto reflected=c.evaluatePoint({c.neg(projection[1])},4,{},"nearest_even");
    check(c.comparePrecisionScalars(projection[0],c.parse("0"))==0&&
          c.comparePrecisionScalars(projection[3],c.parse("0"))==0&&
          c.comparePrecisionScalars(projection[2],reflected[0])==0,
          "Alternating MPFR partners lost sign symmetry under directed rounding.");
    const auto oddMoment=c.precisionTensorMoment(parse(c,{"1e80","1e80-1","1e80-5"}),1,3,130,"nearest_even",false,3);
    check(c.comparePrecisionScalars(oddMoment.at(0),c.parse("-6"))==0,
          "MPFR lost the odd sign or the large-offset fluctuation in the third central moment.");
    const auto covariance=c.precisionTensorCovariance(parse(c,{"1e80-1","1e80","1e80+1","1","3","5"}),
        3,2,130,"nearest_even",true);
    check(c.comparePrecisionScalars(covariance.at(0),c.parse("1"))==0&&
          c.comparePrecisionScalars(covariance.at(1),c.parse("2"))==0&&
          c.comparePrecisionScalars(covariance.at(3),c.parse("4"))==0,"MPFR covariance lost a centered fluctuation.");
    const auto centered=c.precisionTensorMoment(parse(c,{"1e80-1","1e80","1e80+1"}),1,3,130,"nearest_even",false);
    const auto twoThirds=c.evaluatePoint(parse(c,{"2/3"}),130,{},"nearest_even");
    check(c.comparePrecisionScalars(centered[0],twoThirds[0])==0,
          "The MPFR centered variance lost variation near a large offset.");
    const auto high=c.precisionTensorMatmul(left,right,1,3,1,100,"nearest_even",false);
    const auto low=c.precisionTensorMatmul(left,right,1,3,1,20,"nearest_even",false);
    check(c.comparePrecisionScalars(high.front(),c.parse("1"))==0,"MPFR contraction lost the middle coefficient");
    check(c.comparePrecisionScalars(low.front(),c.parse("0"))==0,"MPFR contraction ignored increasing inner-index rounding order");
    const auto highMean=c.precisionTensorMatmul(left,right,1,3,1,100,"nearest_even",false,true);
    const auto lowMean=c.precisionTensorMatmul(left,right,1,3,1,20,"nearest_even",false,true);
    const auto third=c.evaluatePoint(parse(c,{"1/3"}),100,{},"nearest_even");
    check(c.comparePrecisionScalars(highMean.front(),third.front())==0&&
          c.comparePrecisionScalars(lowMean.front(),c.parse("0"))==0,
          "MPFR tensor mean did not divide after ordered accumulation");
    const auto up=c.precisionTensorMatmul(parse(c,{"1/3"}),parse(c,{"1"}),1,1,1,2,"up",false);
    const auto down=c.precisionTensorMatmul(parse(c,{"1/3"}),parse(c,{"1"}),1,1,1,2,"down",false);
    check(c.comparePrecisionScalars(up.front(),c.parse("1/3"))>0&&
          c.comparePrecisionScalars(down.front(),c.parse("1/3"))<0,
          "MPFR contraction ignored the requested rounding policy");
}
#endif

#if defined(PENTA_HAVE_MPFR) && defined(PENTA_HAVE_MPC)
void complexProducts() {
    ScalarContext c(true);
    const auto projection=c.precisionTensorSymmetry(parse(c,{"0","1+I","3+5*I","0"}),
        {2,2},0,1,false,90,"nearest_even");
    check(c.comparePrecisionScalars(projection[1],c.parse("2+3*I"))==0&&
          c.comparePrecisionScalars(projection[2],c.parse("2+3*I"))==0,
          "Complex axis exchange should not conjugate the imaginary coordinates.");
    const auto covariance=c.precisionTensorCovariance(parse(c,{"1+I","3-I","2","4+2*I"}),
        2,2,90,"nearest_even",false);
    const auto expected=parse(c,{"2","-2*I","2*I","2"});
    for(std::size_t i=0;i<4;++i)
        check(c.comparePrecisionScalars(covariance.at(i),expected[i])==0,"MPC covariance is not Hermitian.");
    const auto points=parse(c,{"1+I","3-3*I"});
    check(c.comparePrecisionScalars(c.precisionTensorMoment(points,1,2,90,"nearest_even",false)[0],c.parse("5"))==0&&
          c.comparePrecisionScalars(c.precisionTensorMoment(points,1,2,90,"nearest_even",true)[0],c.parse("10"))==0,
          "Complex variance is the summed variance along its two real coordinates.");
    const auto fourth=c.precisionTensorMoment(points,1,2,90,"nearest_even",false,4);
    const auto eighth=c.precisionTensorMoment(points,1,2,90,"nearest_even",false,8);
    check(c.comparePrecisionScalars(fourth.front(),c.parse("25"))==0&&
          c.comparePrecisionScalars(eighth.front(),c.parse("625"))==0,
          "Complex radial moments must use the squared distance to the complex mean.");
    expectError([&]{c.precisionTensorMoment(points,1,2,90,"nearest_even",false,3);},1);
    const auto result=c.precisionTensorMatmul(parse(c,{"1+I","1-I"}),parse(c,{"1","-1"}),1,2,1,100,"nearest_even",false);
    check(c.comparePrecisionScalars(result.front(),c.parse("2*I"))==0,"MPC contraction applied an implicit conjugation or rounded away the imaginary value");
    const auto average=c.precisionTensorMatmul(parse(c,{"1+I","4-I"}),parse(c,{"1","1"}),
        1,2,1,90,"nearest_even",false,true);
    check(c.comparePrecisionScalars(average.front(),c.parse("5/2"))==0,
        "MPC tensor mean lost a complex coordinate after division");
}
#endif
} // namespace

int main() {
    try {
        exactProducts();
        weightedReductions();
        exactGaussianTensors();
        orderStatistics();
        exactVariance();
        tensorSymmetry();
        exactCovariance();
        exactHigherMoments();
#ifdef PENTA_HAVE_MPFR
        pointProducts();
#endif
#if defined(PENTA_HAVE_MPFR) && defined(PENTA_HAVE_MPC)
        complexProducts();
#endif
        std::cout<<"Precision tensor matmul controls passed.\n";
        return 0;
    } catch(const std::exception& failure) {
        std::cerr<<failure.what()<<'\n';
        return 1;
    }
}
