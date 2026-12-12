#include "symbolic_flint.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <nlohmann/json.hpp>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using Json = nlohmann::json;
using penta::symbolic::core::Error;
using penta::symbolic::core::ScalarContext;
using penta::symbolic::core::executeFlint;
void check(bool test, const char* message) {
    if (!test) throw std::runtime_error(message);
}

#ifdef PENTA_HAVE_FLINT
using Integer = boost::multiprecision::cpp_int;
using Rational = boost::multiprecision::cpp_rational;
Rational readDyadic(const Json& value) {
    Rational a(value.at("mantissa").get<std::string>());
    const auto exponent = std::stoi(value.at("exponent2").get<std::string>());
    if (exponent < 0) a /= Integer(1) << static_cast<unsigned>(-exponent);
    else a *= Integer(1) << static_cast<unsigned>(exponent);
    return a;
}
#endif
}

int main() {
    try {
        ScalarContext context;
        const Json squareMatrix{{"rows", 2}, {"columns", 2}, {"entries", {"1/2", "1/3", "1/7", "1/5"}}};
        const auto determinant = executeFlint(context, squareMatrix, "flint_determinant");
        check(determinant.has_value(), "missing FLINT determinant dispatch");
#ifdef PENTA_HAVE_FLINT
        check(determinant->at("execution") == "completed" &&
              determinant->at("provider").at("name") == "flint", "wrong FLINT provider/status");
        check(context.equal(context.parse(determinant->at("entries").at(0).get<std::string>()),
                            context.parse("11/210")), "wrong exact determinant");

        const auto root = executeFlint(context, {{"entries", {"2"}}, {"bits", 128}}, "flint_sqrt_ball");
        check(root->at("representation") == "rigorous_enclosure" && root->at("verification") != "exact_residual_verified",
              "rigorous interval mislabeled as an exact identity");
        const auto lower = readDyadic(root->at("bounds").at(0));
        const auto upper = readDyadic(root->at("bounds").at(1));
        check(lower > 0 && lower * lower < 2 && upper * upper > 2 &&
              upper - lower <= Rational(1) / (Integer(1) << 120), "the Arb endpoints do not rigorously bracket sqrt(2)");
        const auto zero = executeFlint(context, {{"entries", {"0"}}}, "flint_sqrt_ball");
        check(readDyadic(zero->at("bounds").at(0)) == 0 && readDyadic(zero->at("bounds").at(1)) == 0,
              "zero sqrt should give a point enclosure");
        bool bad = false;
        try { (void)executeFlint(context, {{"entries", {"-1"}}}, "flint_sqrt_ball"); }
        catch (const Error& error) { bad = error.status == 2; }
        check(bad, "a negative sqrt input did not diagnose its domain");
        bad = false;
        try { (void)executeFlint(context, {{"rows", 1}, {"columns", 1}, {"entries", {"sqrt(2)"}}},
                                 "flint_determinant"); }
        catch (const Error& error) { bad = error.status == 1; }
        check(bad, "FLINT Q determinant silently accepted algebraic coefficients");

        const auto range=[](const char* formula,const char* left,const char* right) {
            ScalarContext local;
            return *executeFlint(local,{{"entries",{formula}},{"variables",{"x"}},
                                        {"lower",{left}},{"upper",{right}},{"bits",160}},"certify_range");
        };
        const auto reciprocal=range("1/x","1","2");
        const auto reciprocalBounds=reciprocal.at("bounds");
        check(reciprocal.at("evidence")=="interval_certified" &&
              readDyadic(reciprocalBounds.at(0))<=Rational(1)/2 &&
              readDyadic(reciprocalBounds.at(1))>=1 &&
              reciprocal.at("entries").size()==2 && reciprocal.at("conditions").empty(),
              "Verified reciprocal range must enclose both analytic endpoints and yield reusable values.");
        const auto peak=range("sin(pi*x/2)","1","1");
        const auto peakBounds=peak.at("bounds");
        check(readDyadic(peakBounds.at(0))<=1 && readDyadic(peakBounds.at(1))>=1 &&
              1-readDyadic(peakBounds.at(0))<=Rational(1)/(Integer(1)<<140),
              "Directed enclosure must bracket the exact sine peak.");
        const auto cancelled=range("x/x","-1","1");
        check(cancelled.at("execution")=="partial" && cancelled.at("verification")=="unchecked" &&
              !cancelled.contains("bounds") && !cancelled.at("input").at("conditions").empty(),
              "Cancellation must not certify a box that crosses a removed denominator zero.");
        const auto badLog=range("log(x)","-1","1");
        check(badLog.at("execution")=="partial" && !badLog.contains("entries"),
              "A box crossing the real logarithm boundary must retain an inconclusive result.");

        const Json stableBox{{"entries", {"2-x"}}, {"variables", {"x"}},
                             {"lower", {"1"}}, {"upper", {"3"}}};
        const auto stable = executeFlint(context, stableBox, "certify_equilibrium");
        check(stable->at("coverage") == "complete_for_declared_scope" &&
              stable->at("outcome") == "unique_equilibrium" &&
              stable->at("evidence") == "interval_certified" &&
              stable->at("stability").at("outcome") == "locally_exponentially_stable",
              "x' = 2-x should have exactly one stable equilibrium in [1,3]");
        const auto& stableProof = stable->at("cover").at(0);
        const auto& image = stableProof.at("image_bounds").at(0);
        check(readDyadic(image.at(0)) == 2 && readDyadic(image.at(1)) == 2 &&
              readDyadic(stableProof.at("contraction_row_sum_bounds").at(0).at(1)) == 0 &&
              stableProof.at("preconditioner").at(0).at(0) == "-1",
              "the saved linear certificate does not reproduce the exact fixed-point map");
        const auto saved = Json::parse(stable->dump());
        auto replay = saved.at("input");
        replay["bits"] = saved.at("working_precision_bits");
        replay["boxes"] = saved.at("max_boxes");
        ScalarContext fresh;
        const auto rechecked = executeFlint(fresh, replay, "certify_equilibrium");
        check(rechecked->at("cover") == stable->at("cover"),
              "saved certificate cannot be rechecked from its input after loading");

        auto twoDimensions = Json{{"entries", {"-x+y/4", "-2*y-x/2"}}, {"variables", {"x","y"}},
                                  {"lower", {"-1","-1"}}, {"upper", {"1","1"}}};
        const auto coupled = executeFlint(fresh, twoDimensions, "certify_equilibrium");
        check(coupled->at("outcome") == "unique_equilibrium" &&
              coupled->at("stability").at("outcome") == "locally_exponentially_stable",
              "coupled linear field should certify the origin and the Lyapunov inequality");

        // Stable nonnormal A = [-1, 4; 0, -2] has an indefinite J^T+J.
        // The supplied rational metric satisfies A^T P + P A = -I exactly.
        const Json nonnormal{{"entries", {"-x+4*y", "-2*y"}}, {"variables", {"x","y"}},
                             {"lower", {"-1","-1"}}, {"upper", {"1","1"}}};
        const auto identityTest = executeFlint(fresh, nonnormal, "certify_equilibrium");
        check(identityTest->at("outcome") == "unique_equilibrium" &&
              identityTest->at("stability").at("outcome") == "inconclusive",
              "identity metric incorrectly certified a nonnormal linear system");
        auto weighted = nonnormal;
        weighted["lyapunov_p"] = {"1/2", "2/3", "2/3", "19/12"};
        const auto weightedResult = executeFlint(fresh, weighted, "certify_equilibrium");
        const auto& weightedProof = weightedResult->at("stability");
        check(weightedProof.at("outcome") == "locally_exponentially_stable" &&
              weightedProof.at("positive_leading_principal_minors") == Json::array({"1/2", "25/72"}) &&
              weightedProof.at("positive_ldlt_pivots").size() == 2,
              "supplied exact Lyapunov matrix did not certify stable nonnormal dynamics");
        for (const auto& interval : weightedProof.at("positive_ldlt_pivots"))
            check(readDyadic(interval.at(0)) > 0 && readDyadic(interval.at(0)) <= 1 &&
                  readDyadic(interval.at(1)) >= 1, "interval LDL pivot does not enclose the exact value one");
        auto weightedReplay = Json::parse(weightedResult->dump()).at("input");
        weightedReplay["bits"] = weightedResult->at("working_precision_bits");
        weightedReplay["boxes"] = weightedResult->at("max_boxes");
        ScalarContext replayContext;
        check(executeFlint(replayContext, weightedReplay, "certify_equilibrium")->at("stability") == weightedProof,
              "replaying the saved certificate did not retain its metric");
        for (const auto& invalid : {Json::array({"1", "1/2", "0", "1"}),
                                    Json::array({"1", "1", "1", "1"}),
                                    Json::array({"2", "0", "0", "-1"}),
                                    Json::array({"1", "0", "0", "sqrt(2)"}),
                                    Json::array({"1", "0", "0"})}) {
            weighted["lyapunov_p"] = invalid;
            bool refused = false;
            try { (void)executeFlint(fresh, weighted, "certify_equilibrium"); }
            catch (const Error& e) { refused = e.status == 1; }
            check(refused, "an invalid Lyapunov metric was accepted");
        }
        weighted["lyapunov_p"] = {"1", "0", "0", "1"};
        weighted["entries"] = {"x", "-2*y"};
        check(executeFlint(fresh, weighted, "certify_equilibrium")->at("stability").at("outcome") == "inconclusive",
              "an indefinite Lyapunov derivative was treated as a certificate");

        // The first row of -2J is not diagonally dominant, but LDL proves SPD.
        weighted["entries"] = {"-x-2*y", "-2*x-5*y"};
        const auto ldltOnly = executeFlint(fresh, weighted, "certify_equilibrium");
        check(ldltOnly->at("stability").at("outcome") == "locally_exponentially_stable" &&
              !ldltOnly->at("stability").contains("positive_gershgorin_margins"),
              "interval LDL did not extend the diagonal-dominance sufficient test");

        auto changed = stableBox;
        changed["entries"] = {"x^2+1"};
        changed["lower"] = {"-1/2"};
        changed["upper"] = {"1/2"};
        check(executeFlint(fresh, changed, "certify_equilibrium")->at("outcome") == "excluded",
              "positive field component should exclude equilibria");
        changed["entries"] = {"x^2"};
        changed["boxes"] = 8;
        const auto degenerate = executeFlint(fresh, changed, "certify_equilibrium");
        check(degenerate->at("outcome") == "inconclusive" &&
              degenerate->at("unresolved_boxes").get<unsigned>() > 0 &&
              !degenerate->contains("equilibrium_count"), "degenerate root was given a false count");
        changed["entries"] = {"x^2-2"};
        changed["lower"] = {"-2"};
        changed["upper"] = {"2"};
        changed["boxes"] = 32;
        const auto twoRoots = executeFlint(fresh, changed, "certify_equilibrium");
        check(twoRoots->at("outcome") == "multiple_equilibria" && twoRoots->at("equilibrium_count") == 2,
              "bounded bisection did not certify the two distinct roots of x^2-2");
        changed["entries"] = {"x-1/3"};
        changed["lower"] = {"1/3"};
        changed["upper"] = {"2/3"};
        changed["boxes"] = 1;
        check(executeFlint(fresh, changed, "certify_equilibrium")->at("outcome") == "inconclusive",
              "a root at the exact box boundary was mistaken for a strict interior point");
        changed = stableBox;
        changed["entries"] = {"x-2"};
        check(executeFlint(fresh, changed, "certify_equilibrium")->at("stability").at("outcome") == "unstable",
              "x' = x-2 should certify instability of the equilibrium");
        changed["entries"] = {"(2-x)/x"};
        changed["lower"] = {"9/5"};
        changed["upper"] = {"11/5"};
        check(executeFlint(fresh, changed, "certify_equilibrium")->at("outcome") == "unique_equilibrium",
              "regular rational field did not certify its root");
        changed["entries"] = {"(2-x)/(x-x^2)"};
        changed["lower"] = {"-1"};
        ScalarContext poleContext;
        const auto pole = executeFlint(poleContext, changed, "certify_equilibrium");
        check(pole->at("outcome") == "inconclusive" &&
              pole->at("cover").at(0).at("reason") == "domain_condition_not_verified",
              "rational pole was not recorded as a limitation");

        for (const auto* unsupported : {"t-x", "sqrt(2)-x"}) {
            changed = stableBox;
            changed["entries"] = {unsupported};
            bad = false;
            try { (void)executeFlint(fresh, changed, "certify_equilibrium"); }
            catch (const Error& error) { bad = error.status == 1; }
            check(bad, "unbound clock or unsupported algebraic constant was treated as a Q equilibrium");
        }

#else
        check(determinant->at("execution") == "unavailable_provider", "minimal profile concealed provider availability");
#endif
        std::cout << "Optional FLINT symbolic tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
