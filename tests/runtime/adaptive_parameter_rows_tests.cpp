#include "discovery/adaptive_parameter_rows.hpp"

#include <iostream>
#include <limits>

namespace {
using penta::discovery::AdaptiveSearchSettings;
using penta::discovery::adaptiveParameterRows;

void check(bool condition,const char* reason) {
    if(!condition)throw std::runtime_error(reason);
}

void knownMidpoints() {
    const std::vector<double> lower{0,0},upper{2,100};
    const std::vector<double> points{0,0,2,0,2,100,0,100};
    const std::vector<double> labels{0,1,-1,-2};
    const std::vector<double> ids{7,12,4,20};
    AdaptiveSearchSettings settings;
    settings.samples=8;
    const auto result=adaptiveParameterRows(points,labels,lower,upper,ids,settings);
    check(result.rows==std::vector<double>({2,50,1,0}),
          "Refinement did not use one nearest unlike edge per point with deterministic ID ties.");
    check(result.candidateIds==std::vector<double>({21,22})&&result.parentIds==std::vector<double>({4,12,7,12})&&
          result.proposalCodes==std::vector<double>({1,1}),"Candidate or parent IDs were not retained.");
    check(std::abs(result.distances[0]-std::sqrt(0.5))<1e-15,
          "Coordinate scales did not produce the intended normalized distance.");
    const std::vector<double> reordered{2,100,0,0,0,100,2,0};
    const std::vector<double> reorderedLabels{-1,0,-2,1},reorderedIds{4,7,20,12};
    const auto replay=adaptiveParameterRows(reordered,reorderedLabels,lower,upper,reorderedIds,settings);
    check(replay.rows==result.rows&&replay.parentIds==result.parentIds,
          "Historic row arrival order changed the deterministic candidate sequence.");

    settings.includeUnresolved=false;
    const auto resolved=adaptiveParameterRows(points,labels,lower,upper,ids,settings);
    check(resolved.rows==std::vector<double>({1,0}),"An explicit unresolved exclusion was ignored.");
    settings.minimumDistance=0.75;
    check(adaptiveParameterRows(points,labels,lower,upper,ids,settings).rows.empty(),
          "The normalized edge resolution was ignored.");
}

void reserveAndExplore() {
    const std::vector<double> lower{0,2},upper{4,2};
    const std::vector<double> points{0,2,4,2,2,2,3,2};
    const std::vector<double> labels{3,7,-2,6};
    const std::vector<double> ids{1,2,8,9};
    AdaptiveSearchSettings settings;
    settings.samples=5;
    settings.exploration=2;
    settings.seed=123;
    settings.round=4;
    const auto result=adaptiveParameterRows(points,labels,lower,upper,ids,settings);
    const auto resumed=adaptiveParameterRows(points,labels,lower,upper,ids,settings);
    check(result.rows==resumed.rows&&result.candidateIds==resumed.candidateIds&&result.parentIds==resumed.parentIds,
          "A fixed saved plan did not replay exactly.");
    check(result.rows.size()==8&&result.rows[0]==3.5&&result.rows[2]==1.5,
          "A pending sample prevented refinement of the next unlike edge.");
    check(result.proposalCodes==std::vector<double>({1,1,2,2}),"The explicit exploration quota was lost.");
    check(result.parentIds==std::vector<double>({2,9,1,9,0,0,0,0}),"Exploration should carry zero parent IDs.");
    for(std::size_t i=0;i<result.rows.size();i+=2)
        check(result.rows[i]!=2&&result.rows[i]>=0&&result.rows[i]<=4&&result.rows[i+1]==2,
              "An occupied point or a coordinate outside the region was proposed.");
    ++settings.round;
    const auto next=adaptiveParameterRows(points,labels,lower,upper,ids,settings);
    check(next.rows[4]!=result.rows[4],"The exploration key did not advance to the requested design round.");
}

void extremeAndInvalidRanges() {
    const double big=std::numeric_limits<double>::max();
    const std::vector<double> lo{-big},hi{big},points{-big,big},labels{2,3};
    AdaptiveSearchSettings settings;
    settings.samples=2;
    std::size_t work=0;
    const auto range=adaptiveParameterRows(points,labels,lo,hi,{},settings,[&](std::size_t charge){work+=charge;});
    check(range.rows==std::vector<double>({0})&&range.distances[0]==1&&work>0,
          "Wide opposite-sign ranges must have finite normalized distances and charge the work budget.");

    const auto rejects=[&](std::vector<double> rows,std::vector<double> codes,std::vector<double> ids) {
        try {adaptiveParameterRows(rows,codes,lo,hi,ids,settings);}
        catch(const std::invalid_argument&) {return true;}
        return false;
    };
    check(rejects({0,0},{1,2},{}),"Duplicate points must select an explicit class in one context first.");
    check(rejects({0,1},{1,2},{6,6}),"Duplicate candidate IDs were accepted.");
    check(rejects({0,1},{1.5,2},{}),"Noninteger labels were accepted.");
    check(rejects({0,1},{-3,2},{}),"Unknown sentinel labels were accepted.");
    check(rejects({0,1},{1,2},{9007199254740992.0,3}),"An out-of-range candidate ID was accepted.");
}
}

int main() {
    try {
        knownMidpoints();
        reserveAndExplore();
        extremeAndInvalidRanges();
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
