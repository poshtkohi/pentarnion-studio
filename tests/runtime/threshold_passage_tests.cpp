#include "inference/threshold_passage.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

template<class Exception,class Test>
void rejects(Test checkFailure,const char* message) {
    try {
        checkFailure();
    }catch(const Exception&){
        return;
    }
    throw std::runtime_error(message);
}

void passageCases() {
    using namespace penta::inference;
    const std::vector<double> time{0,.25,1,2};
    const std::vector<double> paths{1,0,0,0, 0,1,.5,0, 1,1,.7,0, 2,2,.9,1};
    ThresholdPassageRequest request;
    request.time=time;
    request.paths=paths;
    request.pathCount=4;
    request.level=1;
    const auto above=sampledThresholdPassage(request);
    check(above.events==3&&above.probability==.75,"The sampled hit estimator has the wrong probability.");
    check(above.firstHitIndex==std::vector<std::size_t>{1,2,0,4}&&
          above.eventOrCensorTime==std::vector<double>{0,.25,2,2},
          "Initial hits, threshold equality, first hits and right-censoring were not distinguished.");
    check(std::abs(above.lower-.30064184258240184)<1e-13&&std::abs(above.upper-.9544127391902995)<1e-13,
          "The Wilson interval disagrees with independently evaluated values for three of four hits.");

    request.direction=PassageDirection::Below;
    request.level=-1;
    const auto none=sampledThresholdPassage(request);
    check(none.events==0&&none.probability==0&&none.lower==0&&none.upper>0&&
          none.eventOrCensorTime==std::vector<double>{2,2,2,2},
          "No sampled hits still require a nonzero upper confidence limit.");
    request.level=0;
    request.confidence=std::nextafter(1.0,0.0);
    const auto all=sampledThresholdPassage(request);
    check(all.events==4&&all.probability==1&&all.upper==1&&all.lower>0&&
          all.firstHitIndex==std::vector<std::size_t>{2,1,1,1},
          "Below-threshold inclusive hits and a confidence near one must be finite.");

    auto malformed=request;
    malformed.pathCount=3;
    rejects<std::invalid_argument>([&]{sampledThresholdPassage(malformed);},"A mismatched path shape was accepted.");
    const std::vector<double> duplicatedTimes{0,.25,.25,2};
    malformed=request;
    malformed.time=duplicatedTimes;
    rejects<std::invalid_argument>([&]{sampledThresholdPassage(malformed);},"A duplicated time was accepted.");
    auto nonfinitePaths=paths;
    nonfinitePaths.back()=std::numeric_limits<double>::quiet_NaN();
    malformed=request;
    malformed.paths=nonfinitePaths;
    rejects<std::invalid_argument>([&]{sampledThresholdPassage(malformed);},"A nonfinite value after a hit was accepted.");
    malformed=request;
    malformed.maximumSamples=15;
    rejects<std::length_error>([&]{sampledThresholdPassage(malformed);},"The work limit was not applied.");
    request.poll=[] {throw std::runtime_error("host cancellation");};
    rejects<std::runtime_error>([&]{sampledThresholdPassage(request);},"Host cancellation did not propagate.");
}

} // namespace

int main() {
    try {
        passageCases();
        std::cout<<"Verified sampled threshold passage, censoring and Wilson interval.\n";
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
