#pragma once

#include "parameter_design.hpp"

#include <cstdint>
#include <set>
#include <tuple>

namespace penta::discovery {

struct AdaptiveSearchSettings {
    std::size_t samples=16, exploration=0, maximumElements=1000000;
    std::uint64_t seed=0, round=0;
    double minimumDistance=0;
    bool includeUnresolved=true;
};

struct AdaptiveParameterRows {
    // Parent IDs are sorted and one-based. Zero parent IDs identify exploration.
    std::vector<double> rows, candidateIds, parentIds, distances, proposalCodes;
};

inline AdaptiveParameterRows adaptiveParameterRows(
    std::span<const double> points,std::span<const double> classes,std::span<const double> lower,
    std::span<const double> upper,std::span<const double> ids,const AdaptiveSearchSettings& settings,
    const std::function<void(std::size_t)>& account={}) {
    constexpr std::size_t maxRows=2048,maxCoordinates=64,maxProposals=512,pairWorkLimit=32000000;
    constexpr std::uint64_t maxExactId=9007199254740991ULL;
    constexpr double pending=-2, unresolved=-1;
    const auto columns=lower.size(), count=classes.size();
    if(columns<1||columns>maxCoordinates||upper.size()!=columns||count<1||count>maxRows||
       points.size()!=count*columns||(!ids.empty()&&ids.size()!=count))
        throw std::invalid_argument("Refinement needs 1..2048 distinct rows, 1..64 real bounds and one class per row.");
    if(settings.samples<1||settings.samples>maxProposals||settings.exploration>settings.samples||
       columns>settings.maximumElements/settings.samples||settings.samples>settings.maximumElements/2)
        throw std::invalid_argument("Refinement exceeds its proposal or matrix budget.");
    if(!std::isfinite(settings.minimumDistance)||settings.minimumDistance<0||settings.minimumDistance>1)
        throw std::invalid_argument("minimum_distance must be a finite number from zero to one.");
    for(std::size_t c=0;c<columns;++c)
        if(!std::isfinite(lower[c])||!std::isfinite(upper[c])||lower[c]>upper[c])
            throw std::invalid_argument("Refinement bounds must be finite and ordered.");
    const std::size_t pairWork=count*(count-1)*columns/2;
    if(pairWork>pairWorkLimit)
        throw std::invalid_argument("The exact nearest-pair search exceeds its bounded pair-work allowance.");

    std::set<std::vector<double>> occupied;
    std::set<std::uint64_t> usedIds;
    std::uint64_t largestId=0;
    std::vector<std::uint64_t> sourceIds;
    std::vector<double> normalized;
    sourceIds.reserve(count);
    normalized.reserve(points.size());
    std::size_t activeCoordinates=0;
    for(std::size_t c=0;c<columns;++c)activeCoordinates+=lower[c]!=upper[c];
    if(account)account(points.size());
    for(std::size_t row=0;row<count;++row) {
        const auto label=classes[row];
        if(!std::isfinite(label)||std::trunc(label)!=label||label<pending||label>2147483647.0)
            throw std::invalid_argument("Classes must be integer labels. Use -1 for unresolved and -2 for pending.");
        const auto id=ids.empty()?static_cast<double>(row+1):ids[row];
        if(!std::isfinite(id)||id<1||id>static_cast<double>(maxExactId)||std::trunc(id)!=id||
            !usedIds.insert(static_cast<std::uint64_t>(id)).second)
            throw std::invalid_argument("Candidate IDs must be distinct exactly representable positive integers.");
        largestId=std::max(largestId,static_cast<std::uint64_t>(id));
        sourceIds.push_back(static_cast<std::uint64_t>(id));
        auto from=points.begin()+static_cast<std::ptrdiff_t>(row*columns);
        std::vector<double> input(from,from+static_cast<std::ptrdiff_t>(columns));
        for(std::size_t c=0;c<columns;++c) {
            const auto value=input[c],lo=lower[c],hi=upper[c];
            if(!std::isfinite(value)||value<lo||value>hi)
                throw std::invalid_argument("Every candidate coordinate must lie in its supplied finite bounds.");
            if(lo==hi)normalized.push_back(0);
            else {
                const auto width=hi-lo;
                normalized.push_back(std::isfinite(width)?(value-lo)/width:
                    (value*0.5-lo*0.5)/(hi*0.5-lo*0.5));
            }
        }
        if(!occupied.insert(std::move(input)).second)
            throw std::invalid_argument("Adaptive refinement needs one class per distinct candidate and fixed experimental context.");
    }

    struct Edge {
        double distanceSquared=2;
        std::uint64_t firstId=0,secondId=0;
        std::size_t firstRow=0,secondRow=0;
    };
    const auto order=[](const Edge& a,const Edge& b) {
        return std::tie(a.distanceSquared,a.firstId,a.secondId)<std::tie(b.distanceSquared,b.firstId,b.secondId);
    };
    std::vector<Edge> nearest(count);
    const auto allowed=[&](double label) {
        return label!=pending&&(settings.includeUnresolved||label!=unresolved);
    };
    std::vector<double> middle(columns);
    const auto midpoint=[&](std::size_t first,std::size_t second) {
        for(std::size_t c=0;c<columns;++c)middle[c]=std::midpoint(points[first*columns+c],points[second*columns+c]);
    };

    const auto refinementLimit=settings.samples-settings.exploration;
    if(refinementLimit&&activeCoordinates) {
        const double minimumSquared=settings.minimumDistance*settings.minimumDistance;
        for(std::size_t i=0;i<count;++i) {
            if(account)account((count-i-1)*columns);
            if(!allowed(classes[i]))continue;
            for(std::size_t j=i+1;j<count;++j) {
                if(classes[i]==classes[j]||!allowed(classes[j]))continue;
                double squared=0;
                for(std::size_t c=0;c<columns;++c) {
                    const auto delta=normalized[i*columns+c]-normalized[j*columns+c];
                    squared+=delta*delta;
                }
                const double normalizedSquared=squared/static_cast<double>(activeCoordinates);
                if(normalizedSquared<=minimumSquared)continue;
                const auto first=sourceIds[i]<sourceIds[j]?i:j;
                const auto second=first==i?j:i;
                const Edge edge{normalizedSquared,sourceIds[first],sourceIds[second],first,second};
                const bool improveI=order(edge,nearest[i]),improveJ=order(edge,nearest[j]);
                if(!improveI&&!improveJ)continue;
                midpoint(first,second);
                if(occupied.contains(middle))continue;
                if(improveI)nearest[i]=edge;
                if(improveJ)nearest[j]=edge;
            }
        }
        std::sort(nearest.begin(),nearest.end(),order);
    }

    AdaptiveParameterRows result;
    const auto append=[&](const std::vector<double>& values,std::uint64_t firstId,std::uint64_t secondId,
                         double distance,double code) {
        if(!occupied.insert(values).second)return;
        if(largestId==maxExactId)throw std::invalid_argument("No more exactly representable adaptive candidate IDs remain.");
        result.rows.insert(result.rows.end(),values.begin(),values.end());
        result.candidateIds.push_back(static_cast<double>(++largestId));
        result.parentIds.push_back(static_cast<double>(firstId));
        result.parentIds.push_back(static_cast<double>(secondId));
        result.distances.push_back(distance);
        result.proposalCodes.push_back(code);
    };
    for(const auto& edge:nearest) {
        if(!edge.firstId||result.candidateIds.size()>=refinementLimit)break;
        midpoint(edge.firstRow,edge.secondRow);
        append(middle,edge.firstId,edge.secondId,std::sqrt(edge.distanceSquared),1);
    }
    if(settings.exploration&&activeCoordinates) {
        // Sequence keyed by an explicit round allows exact regeneration on resume.
        auto key=settings.seed^(settings.round+0x9e3779b97f4a7c15ULL);
        key=(key^(key>>30))*0xbf58476d1ce4e5b9ULL;
        key=(key^(key>>27))*0x94d049bb133111ebULL;
        key^=key>>31;
        const auto exploration=latinHypercubeRows(lower,upper,settings.exploration,key,settings.maximumElements,account);
        for(auto i=exploration.begin();i!=exploration.end();i+=static_cast<std::ptrdiff_t>(columns)) {
            std::copy_n(i,columns,middle.begin());
            append(middle,0,0,0,2);
        }
    }
    return result;
}
}
