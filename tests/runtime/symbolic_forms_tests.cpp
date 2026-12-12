#include "symbolic_forms.hpp"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace penta::symbolic::core;
using Json = nlohmann::json;

namespace {
void check(bool condition, std::string_view detail) {
    if (!condition) throw std::runtime_error(std::string(detail));
}

Json exterior(ScalarContext& context, int degree, const Json& values) {
    return executeExteriorForm(context, {{"action", "exterior"}, {"degree", degree},
        {"variables", {"x","y","z"}}, {"entries", values}});
}

Json wedge(ScalarContext& context, int firstDegree, int secondDegree, const Json& first, const Json& second) {
    return executeExteriorForm(context, {{"action", "wedge"}, {"degree", firstDegree}, {"other_degree", secondDegree},
        {"variables", {"x","y","z"}}, {"entries", first}, {"other_entries", second}});
}
}

int main() {
    try {
        ScalarContext context;
        const auto one = Json::array({0,0,"x*y"});
        const auto two = exterior(context, 1, one);
        check(two.at("indices") == Json::array({Json::array({0,1}),Json::array({0,2}),Json::array({1,2})}),
              "Two-form components follow lexicographic coordinate order.");
        check(two.at("entries") == Json::array({"0","y","x"}),
              "d(x*y dz) equals y dx^dz plus x dy^dz.");
        const auto three = exterior(context, 2, two.at("entries"));
        check(three.at("entries") == Json::array({"0"}), "The exterior derivative squares to zero.");
        check(exterior(context, 3, three.at("entries")).at("entries").empty(),
              "The derivative of a top-degree form has no components.");

        const auto dx = Json::array({1,0,0});
        const auto dy = Json::array({0,1,0});
        check(wedge(context,1,1,dx,dy).at("entries") == Json::array({"1","0","0"}),
              "dx wedged with dy has a positive first component.");
        const auto reversed = wedge(context,1,1,dy,dx).at("entries");
        check(context.equal(context.parse(reversed.at(0).get<std::string>()),context.integer(-1)),
              "Reversing two one-forms negates their wedge.");
        check(wedge(context,1,1,dx,dx).at("entries") == Json::array({"0","0","0"}),
              "A repeated coordinate vanishes in the wedge.");
        const auto dyDz = Json::array({0,0,1});
        check(wedge(context,1,2,dx,dyDz).at("entries") == wedge(context,2,1,dyDz,dx).at("entries"),
              "A one-form and two-form commute under the graded wedge rule.");

        const auto vectorForm=[&](const char* action,int degree,const Json& values,const Json& vector) {
            return executeExteriorForm(context,{{"action",action},{"degree",degree},{"variables",{"x","y","z"}},
                {"entries",values},{"vector_entries",vector}});
        };
        const auto contraction=vectorForm("interior",2,Json::array({1,0,0}),Json::array({"x","-y","z"}));
        check(contraction.at("degree")==1&&contraction.at("entries")==Json::array({"y","x","0"}),
              "Interior product has the wrong component signs.");
        const auto stationary=vectorForm("lie",1,Json::array({0,"x",0}),Json::array({"x","-y","z"}));
        check(stationary.at("entries")==Json::array({"0","0","0"}),
              "Cartan terms failed to cancel exactly.");
        const auto scalarDerivative=vectorForm("lie",0,Json::array({"x*y"}),Json::array({"x","y","z"}));
        check(context.zero(context.sub(context.parse(scalarDerivative.at("entries").at(0).get<std::string>()),
              context.parse("2*x*y")))=="proved","Lie differentiation of a scalar did not follow the vector.");
        const auto top=vectorForm("lie",3,Json::array({1}),Json::array({"x","y","z"}));
        check(top.at("entries")==Json::array({"3"}),"Top-form Lie derivative must give the divergence.");

        bool rejected = false;
        try { exterior(context,1,Json::array({0,0})); }
        catch (const Error& error) { rejected=error.status==1; }
        check(rejected, "A form with missing components fails clearly.");
        std::cout << "Exterior derivative and wedge checks passed.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return EXIT_FAILURE;
    }
}
