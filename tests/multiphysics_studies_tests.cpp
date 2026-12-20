#include "penta/checkpoint.hpp"
#include "penta/studies.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>

namespace {
using namespace penta::mp;
using Row=std::vector<double>;
using Matrix=std::vector<Row>;
using Axes=std::vector<SweepAxis>;
using Id=std::size_t;
int checks=0;
void require(bool ok,const char* what) {
    if (!ok) throw std::runtime_error(what);
    ++checks;
}
template<class E=std::invalid_argument> void reject(const auto& op) {
    try { op(); }
    catch (const E&) { ++checks; return; }
    throw std::runtime_error("Expected exception.");
}
struct Cancel {};

void axes() {
    // A purely resistive element at fixed applied voltage.
    const Axes axes{{"voltage",{0,2,4}},{"resistance",{1,2}}};
    const auto circuit=[](const Row& p,const std::any* previous) {
        require(previous==nullptr,"Noncontinuation must not pass a state.");
        const auto current=p[0]/p[1];
        return SweepValue{current,{current,current*p[0]},sizeof(double)};
    };
    const auto all=sweep(axes,{},circuit);
    require(all.points==Matrix{{0,1},{0,2},{2,1},{2,2},{4,1},{4,2}},"Cartesian order");
    require(all.attempts==6 && !all.bisections && all.results.size()==6,"Unexpected Cartesian counts");
    require(all.results[5].metrics==Row{2,8},"Power");
    SweepOptions paired;
    paired.paired=true;
    reject([&]{sweep(axes,paired,circuit);});
    const auto pairs=sweep({axes[0],{"resistance",{1,1,2}}},paired,circuit);
    require(pairs.points==Matrix{{0,1},{2,1},{4,2}},"Paired order");
    require(pairs.results[1].metrics==Row{2,4},"Paired current and power");

    Id calls=0;
    const auto forbidden=[&](const Row&,const std::any*){
        ++calls;
        return SweepValue{};
    };
    for (const auto& bad:std::vector<Axes>{{},{{"X",{}}},{{"",{1}}},{{"a",{1}},{"a",{2}}},
            {{"x",{0,std::numeric_limits<double>::infinity()}}},Axes(97,axes[0])})
        reject([&]{sweep(bad,{},forbidden);});
    reject([&]{sweep(axes,{},{});});
    auto o=SweepOptions{};
    o.maxPoints=5;
    reject<std::length_error>([&]{sweep(axes,o,forbidden);});
    o.maxPoints=6;
    o.maxAttempts=5;
    reject<std::length_error>([&]{sweep(axes,o,forbidden);});
    o.maxAttempts=6;
    o.maxBytes=1;
    reject<std::length_error>([&]{sweep(axes,o,forbidden);});
    o.maxBisections=65;
    reject([&]{sweep(axes,o,forbidden);});
    reject<Cancel>([&]{sweep(axes,{},forbidden,[]{throw Cancel{};});});
    require(calls==0,"Invalid sweeps must fail before starting solves.");

    reject<std::length_error>([&]{sweep(axes,{},[](const Row&,const std::any*){
        return SweepValue{1,{},std::numeric_limits<Id>::max()};
    });});
    reject([&]{sweep(axes,{},[](const Row& p,const std::any*){
        return SweepValue{1,Row(static_cast<Id>(p[1]))};
    });});
    reject([&]{sweep(axes,{},[](const Row&,const std::any*){
        return SweepValue{1,{std::numeric_limits<double>::quiet_NaN()}};
    });});
}

void continuation() {
    const Axes path{{"x",{0,4}},{"y",{10,2}}};
    SweepOptions o;
    o.paired=o.continuation=true;
    Matrix visited;
    const auto solve=[&](const Row& p,const std::any* old) {
        if (old) {
            const auto& prev=std::any_cast<const Row&>(*old);
            require(p[0]>prev[0] && p[1]<prev[1],"Trial state replaced a committed state.");
            if (p[0]-prev[0]>1) throw SweepRetry("Convergence radius exceeded.");
        } else require(p==Row{0,10},"First solve needs no guess.");
        visited.push_back(p);
        return SweepValue{p,{p[0]*p[1]},sizeof(double)*p.size()};
    };
    const auto result=sweep(path,o,solve);
    require(visited==Matrix{{0,10},{1,8},{2,6},{3,4},{4,2}},"Nested bisection sequence");
    require(result.points==Matrix{{0,10},{4,2}} && result.results.size()==2,"Intermediate results leaked.");
    require(result.attempts==8 && result.bisections==3,"Wrong recovery statistics.");
    require(std::any_cast<Row>(result.results[0].state)==Row{0,10},"Warm state changed.");
    require(result.results[1].metrics==Row{8},"Recovery reached wrong point.");
    o.maxBisections=2;
    reject<SweepRetry>([&]{sweep(path,o,solve);});
    o.maxBisections=8;
    o.maxAttempts=6;
    reject<std::length_error>([&]{sweep(path,o,solve);});
    o.maxAttempts=10;
    reject([&]{sweep(path,o,[](const Row&,const std::any*){return SweepValue{};});});
    int calls=0;
    reject<Cancel>([&]{sweep(path,o,[&](const Row& p,const std::any* old) {
        ++calls;
        if (old) throw Cancel{};
        return SweepValue{p,{}};
    });});
    require(calls==2,"Cancellation initiated recovery.");
    reject<SweepRetry>([&]{sweep({{"x",{1,std::nextafter(1.,2.)}}},o,[](const Row& p,const std::any* old) {
        if (old) throw SweepRetry("No distinct midpoint.");
        return SweepValue{p,{}};
    });});
}

std::string bytes(std::string_view str) {
    std::string out;
    for (Id i=0;i<str.size();i+=2)
        out.push_back(static_cast<char>(std::stoi(std::string(str.substr(i,2)),nullptr,16)));
    return out;
}
void checkpoint() {
    const Checkpoint original{"bar-v1",std::string("mesh\0study",10),3.75,{{-0.,300,310},{2,1}},{5,0.1},
                              {0,1,std::numeric_limits<std::uint64_t>::max()}};
    const auto encoded=encodeCheckpoint(original);
    const auto c=decodeCheckpoint(encoded,"bar-v1",encoded.size());
    require(c.payload==original.payload && c.compatibility==original.compatibility && c.time==3.75,
            "Header or model snapshot changed.");
    require(c.state==original.state && c.parameters==original.parameters && c.eventCounts==original.eventCounts,
            "Array mismatch.");
    require(std::signbit(c.state[0][0]) && encodeCheckpoint(c,encoded.size())==encoded,"Exact restart state changed.");
    for (Id n=0;n<encoded.size();++n) {
        reject([&]{decodeCheckpoint(std::string_view(encoded).substr(0,n),"bar-v1");});
        auto damaged=encoded;
        damaged[n]^=1;
        reject([&]{decodeCheckpoint(damaged,"bar-v1");});
    }
    reject([&]{decodeCheckpoint(encoded+"z","bar-v1");});
    reject([&]{decodeCheckpoint(encoded,"bar-v2");});
    reject<std::length_error>([&]{decodeCheckpoint(encoded,"bar-v1",encoded.size()-1);});
    reject<std::length_error>([&]{encodeCheckpoint(c,encoded.size()-1);});

    const auto bad=[&](const auto& change){
        auto copy=c;
        change(copy);
        reject([&]{encodeCheckpoint(copy);});
    };
    bad([](Checkpoint& v){v.state[1].clear();});
    bad([](Checkpoint& v){v.state.resize(17,Row{1});});
    bad([](Checkpoint& v){v.state[0][0]=std::numeric_limits<double>::infinity();});
    bad([](Checkpoint& v){v.parameters.resize(97);});
    bad([](Checkpoint& v){v.parameters[0]=std::numeric_limits<double>::quiet_NaN();});
    bad([](Checkpoint& v){v.eventCounts.resize(100001);});
    bad([](Checkpoint& v){v.time=std::numeric_limits<double>::infinity();});
    bad([](Checkpoint& v){v.compatibility.clear();});
    bad([](Checkpoint& v){v.state.clear();v.payload.clear();});

    // Independent fixture produced with little-endian struct.pack and zlib.crc32.
    const auto known=bytes("504d5053544154450100000001000000000000000000f03f01000000000000000000000000000000000000004d010000000000000000000000000004c01c97aef1");
    require(encodeCheckpoint({"M","",1,{{-2.5}},{},{}})==known,"Nonportable encoding.");
    require(decodeCheckpoint(known,"M").state==Matrix{{-2.5}},"Portable decode");
    // Correct checksum, invalid numeric data.
    reject([&]{decodeCheckpoint(bytes("504d5053544154450100000001000000000000000000f03f01000000000000000000000000000000000000004d0100000000000000000000000000f87fb0977912"),"M");});

    Checkpoint opaque;
    opaque.compatibility="studio";
    opaque.payload=std::string(65536,'a');
    const auto data=encodeCheckpoint(opaque);
    require(decodeCheckpoint(data,"studio").payload==opaque.payload,"Loss of opaque-only payload.");
    int polls=0;
    const auto cancel=[&]{if (++polls==4) throw Cancel{};};
    reject<Cancel>([&]{encodeCheckpoint(opaque,100000,cancel);});
    polls=0;
    reject<Cancel>([&]{decodeCheckpoint(data,"studio",100000,cancel);});
}
} // namespace

int main() {
    try {
        axes();
        continuation();
        checkpoint();
        std::cout<<checks<<" parameter sweep and checkpoint checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
