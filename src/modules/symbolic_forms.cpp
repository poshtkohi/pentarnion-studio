#include "symbolic_forms.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace penta::symbolic::core {
namespace {

using Json = nlohmann::json;
using Index = std::vector<std::size_t>;
using Coordinates = std::vector<std::string>;
using Form = std::map<Index, Expr>;

std::vector<Index> indices(std::size_t dimension, std::size_t degree) {
    std::vector<Index> keys;
    if (degree > dimension) return keys;
    Index selected;
    const auto visit = [&](auto&& self, std::size_t start) {
        if (selected.size() == degree) {
            keys.push_back(selected);
            return;
        }
        for (std::size_t position = start; position + degree - selected.size() <= dimension; ++position) {
            selected.push_back(position);
            self(self, position + 1);
            selected.pop_back();
        }
    };
    visit(visit, 0);
    return keys;
}

Form readForm(ScalarContext& context, const Json& entries, std::size_t dimension, std::size_t degree) {
    const auto keys = indices(dimension, degree);
    if (!entries.is_array() || entries.size() != keys.size())
        throw Error(1, "Form coefficient count must match its degree and coordinate dimension.");
    Form form;
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const auto& entry = entries[i];
        Expr value;
        if (entry.is_string()) value = context.parse(entry.get_ref<const std::string&>());
        else if (entry.is_number_integer()) value = context.rational(entry.dump());
        else if (entry.is_number_float()) value = context.approximate(entry.get<double>());
        else throw Error(1, "A form coefficient requires a symbolic scalar.");
        form.emplace(keys[i], std::move(value));
    }
    return form;
}

Form exterior(ScalarContext& context, const Form& form, const Coordinates& coordinates,
              std::size_t outputDegree) {
    Form result;
    for (const auto& key : indices(coordinates.size(), outputDegree)) {
        auto coefficient = context.integer(0);
        for (std::size_t i = 0; i < key.size(); ++i) {
            auto source = key;
            source.erase(source.begin() + i);
            const auto partial = context.diff(form.at(source), coordinates[key[i]]);
            coefficient = i % 2 ? context.sub(coefficient, partial) : context.add(coefficient, partial);
        }
        result.emplace(key, std::move(coefficient));
    }
    return result;
}

Form interior(ScalarContext& context,const Form& form,const Form& vector,std::size_t dimension,
              std::size_t outputDegree) {
    Form result;
    for(const auto& key:indices(dimension,outputDegree))result.emplace(key,context.integer(0));
    for(const auto& [key,value]:form) {
        for(std::size_t i=0;i<key.size();++i) {
            context.tick();
            auto target=key;
            target.erase(target.begin()+static_cast<Index::difference_type>(i));
            const auto term=context.mul(value,vector.at(Index{key[i]}));
            auto& coefficient=result.at(target);
            coefficient=i%2?context.sub(coefficient,term):context.add(coefficient,term);
        }
    }
    return result;
}

Form lie(ScalarContext& context,const Form& original,const Form& vector,
         const Coordinates& coordinates,std::size_t degree) {
    auto result=interior(context,exterior(context,original,coordinates,degree+1),
                         vector,coordinates.size(),degree);
    if(degree>0) {
        const auto derivative=exterior(context,interior(context,original,vector,coordinates.size(),degree-1),
                                       coordinates,degree);
        for(auto& [key,value]:result)value=context.add(value,derivative.at(key));
    }
    return result;
}

Form wedge(ScalarContext& context, const Form& left, const Form& right, std::size_t dimension,
           std::size_t outputDegree) {
    Form result;
    const auto zero = context.integer(0);
    for (const auto& key : indices(dimension, outputDegree))
        result.emplace(key, zero);
    if (result.empty()) return result;
    for (const auto& [a, first] : left) {
        if (context.isZero(first)) continue;
        for (const auto& [b, second] : right) {
            context.tick();
            if (context.isZero(second)) continue;
            bool negative = false;
            auto joined = a;
            joined.insert(joined.end(), b.begin(), b.end());
            for (const auto index : a)
                for (const auto following : b)
                    if (index > following) negative = !negative;
            std::sort(joined.begin(), joined.end());
            if (std::adjacent_find(joined.begin(), joined.end()) != joined.end()) continue;
            const auto term = context.mul(first, second);
            auto& coefficient = result.at(joined);
            coefficient = negative ? context.sub(coefficient, term) : context.add(coefficient, term);
        }
    }
    return result;
}

} // namespace

Json executeExteriorForm(ScalarContext& context, const Json& request) {
    const auto coordinates = request.at("variables").get<Coordinates>();
    const auto dimension = coordinates.size();
    if (dimension == 0 || dimension > 8) throw Error(7, "Forms require 1..8 coordinate symbols.");
    const auto action = request.at("action").get<std::string>();
    const bool vectorAction=action=="interior"||action=="lie";
    if(action!="exterior"&&action!="wedge"&&!vectorAction)
        throw Error(1,"Unknown alternating-form operation.");
    std::set<std::string> known;
    for (const auto& coordinate : coordinates) {
        context.variable(coordinate);
        if (!known.insert(coordinate).second)
            throw Error(1, "Form coordinates must have distinct symbolic identities.");
    }
    const auto degree = request.at("degree").get<std::size_t>();
    const auto otherDegree = action == "wedge" ? request.at("other_degree").get<std::size_t>() : 1;
    if (degree > 16 || otherDegree > 16) throw Error(7, "Form degree exceeds the supported bound.");
    if(vectorAction&&(degree>dimension||context.complex()||context.approximate()||
                      (action=="interior"&&degree==0)))
        throw Error(1,"Use an exact real form with a supported degree for a vector-field operation.");
    const auto original=readForm(context,request.at("entries"),dimension,degree);
    std::size_t outputDegree=degree+otherDegree;
    Form output;
    if(vectorAction) {
        const auto vector=readForm(context,request.at("vector_entries"),dimension,1);
        if(context.approximate())throw Error(1,"Vector-field form operations need exact real inputs.");
        if(action=="interior") {
            outputDegree=degree-1;
            output=interior(context,original,vector,dimension,outputDegree);
        } else {
            outputDegree=degree;
            output=lie(context,original,vector,coordinates,degree);
        }
    } else if(action=="exterior")output=exterior(context,original,coordinates,outputDegree);
    else output=wedge(context,original,readForm(context,request.at("other_entries"),dimension,otherDegree),
                      dimension,outputDegree);
    Json entries = Json::array(), ordering = Json::array();
    std::size_t bytes = 0;
    for (const auto& [index, coefficient] : output) {
        auto value = context.source(context.simplify(coefficient));
        bytes += value.size();
        if (bytes > 2 * 1024 * 1024) throw Error(7, "Form output exceeds 2 MiB.");
        entries.push_back(std::move(value));
        ordering.push_back(index);
    }
    return {{"entries", std::move(entries)}, {"rows", output.size()}, {"columns", 1},
            {"degree", outputDegree}, {"indices", std::move(ordering)}};
}

} // namespace penta::symbolic::core
