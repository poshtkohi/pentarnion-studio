// Included after exact Sturm sign-table support.

namespace root_partition {
constexpr int allRoots = -1;
constexpr int excluded = -2;

struct Counts {
    int degree = excluded, real = excluded, complex = excluded, multiplicity = excluded;
    std::string_view kind = "excluded";
};

std::optional<int> fractionSign(const feasibility::Atom& atom, const std::vector<int>& signs) {
    if (atom.undefined) return {};
    const auto fraction = atom.tests.front().value;
    if (const int denominator = signs[fraction.denominator]; denominator != 0)
        return signs[fraction.numerator] * denominator;
    return {};
}

Counts quadraticCounts(int a,int b,int c,int discriminant) {
    if(a!=0) {
        if(discriminant<0)return {2,0,2,1,"quadratic"};
        if(discriminant>0)return {2,2,2,1,"quadratic"};
        return {2,1,1,2,"quadratic_repeated"};
    }
    if(b!=0)return {1,1,1,1,"linear"};
    if(c!=0)return {0,0,0,0,"constant"};
    return {allRoots,allRoots,allRoots,allRoots,"identically_zero"};
}

Counts countsAt(const std::vector<feasibility::Atom>& coefficients,
                const feasibility::Atom& domain, const std::vector<int>& signs) {
    if (feasibility::evaluateAtom(domain, signs) != feasibility::CellTruth::True) return {};
    const auto a = fractionSign(coefficients[0], signs), b = fractionSign(coefficients[1], signs);
    const auto c = fractionSign(coefficients[2], signs), discriminant = fractionSign(coefficients[3], signs);
    if (!a || !b || !c || !discriminant) return {};

    return quadraticCounts(*a,*b,*c,*discriminant);
}

Counts cubicCountsAt(const std::vector<feasibility::Atom>& tests,
                    const feasibility::Atom& domain,const std::vector<int>& signs) {
    if(feasibility::evaluateAtom(domain,signs)!=feasibility::CellTruth::True)return {};
    std::array<int,7> values{};
    for(std::size_t i=0;i<values.size();++i) {
        const auto value=fractionSign(tests[i],signs);
        if(!value)return {};
        values[i]=*value;
    }
    const auto [a,b,c,d,discriminant,firstSubdiscriminant,quadraticDiscriminant]=values;
    if(a==0)return quadraticCounts(b,c,d,quadraticDiscriminant);
    if(discriminant>0)return {3,3,3,1,"cubic"};
    if(discriminant<0)return {3,1,3,1,"cubic"};
    if(firstSubdiscriminant==0)return {3,1,1,3,"cubic_triple"};
    return {3,2,2,2,"cubic_double"};
}

void addCubicTests(ScalarContext& context,std::vector<Expr>& coefficients) {
    const auto a=coefficients[0],b=coefficients[1],c=coefficients[2],d=coefficients[3];
    const auto product=[&](std::initializer_list<Expr> terms) {
        auto result=context.integer(1);
        for(const auto& term:terms)result=context.mul(result,term);
        return result;
    };
    const auto a2=context.pow(a,2),b2=context.pow(b,2),b3=context.pow(b,3);
    const auto c2=context.pow(c,2),c3=context.pow(c,3),d2=context.pow(d,2);
    auto discriminant=product({b2,c2});
    discriminant=context.sub(discriminant,product({context.integer(4),a,c3}));
    discriminant=context.sub(discriminant,product({context.integer(4),b3,d}));
    discriminant=context.sub(discriminant,product({context.integer(27),a2,d2}));
    discriminant=context.add(discriminant,product({context.integer(18),a,b,c,d}));
    coefficients.push_back(std::move(discriminant));
    coefficients.push_back(context.sub(b2,product({context.integer(3),a,c})));
    coefficients.push_back(context.sub(c2,product({context.integer(4),b,d})));
}

std::size_t sturmAtInfinity(Ring& ring,const Sturm& sequence,bool negative) {
    std::size_t count=0;
    int previous=0;
    for(const auto& term:sequence) {
        ring.context.tick();
        const auto& [powers,coefficient]=*term.rbegin();
        auto sign=feasibility::signOf(coefficient);
        if(negative&&degree(powers)%2!=0)sign=-sign;
        if(previous&&previous!=sign)++count;
        previous=sign;
    }
    return count;
}

void checkRootSample(Ring& ring,const Polynomial& polynomial,const Counts& expected) {
    const auto actualDegree=polynomial.empty()?allRoots:static_cast<int>(degree(polynomial.rbegin()->first));
    if(actualDegree!=expected.degree)throw Error(4,"Cubic sample degree disagrees with the exact sign classification.");
    if(actualDegree<1)return;
    auto repeated=ring.gcd(polynomial,ring.derivative(polynomial,0));
    const auto squarefree=ring.exactQuotient(polynomial,repeated);
    const auto sturm=sturmSequence(ring,squarefree);
    const auto left=sturmAtInfinity(ring,sturm,true),right=sturmAtInfinity(ring,sturm,false);
    int maximumMultiplicity=1;
    while(!constantPolynomial(repeated)) {
        repeated=ring.gcd(repeated,ring.derivative(repeated,0));
        ++maximumMultiplicity;
    }
    if(left<right||left-right!=static_cast<std::size_t>(expected.real)||
       degree(squarefree.rbegin()->first)!=static_cast<unsigned>(expected.complex)||
       maximumMultiplicity!=expected.multiplicity)
        throw Error(4,"Independent exact Sturm counts disagree with the parameter sample classification.");
}

void checkCubicSample(Ring& ring,const std::vector<Ring::Fraction>& coefficients,
                      const Rational& sample,const Counts& expected) {
    auto polynomial=ring.zero();
    for(std::size_t i=0;i<coefficients.size();++i) {
        const auto& fraction=coefficients[i];
        const auto denominator=atPoint(ring,fraction.denominator,sample);
        if(denominator==0)throw Error(4,"An admitted cubic sample has a zero coefficient denominator.");
        Monomial exponent{};
        exponent[0]=static_cast<std::uint8_t>(coefficients.size()-1-i);
        ring.addTerm(polynomial,exponent,atPoint(ring,fraction.numerator,sample)/denominator);
    }
    checkRootSample(ring,polynomial,expected);
}

std::string describe(const Counts& counts) {
    if (counts.degree == excluded) return "Excluded by a source domain condition.";
    if (counts.degree == allRoots) return "The polynomial vanishes identically.";
    if(counts.degree==3) {
        if(counts.multiplicity==3)return "One triple real root.";
        if(counts.multiplicity==2)return "Two distinct real roots, one double.";
        return counts.real==3?"Three distinct real roots.":"One real root and two nonreal roots.";
    }
    if (counts.multiplicity == 2) return "One real root of multiplicity two.";
    if (counts.degree == 1) return "Linear with one real root.";
    if (counts.real == 2) return "Two distinct real roots.";
    if (counts.complex == 2) return "Two distinct nonreal roots.";
    return "Nonzero constant with no roots.";
}

#include "symbolic_multivariate_root_regions.inc"

Json run(Ring& ring,const Json& request,bool cubic) {
    if(ring.ids.size()>1)return classifyMultivariate(ring,request,cubic);
    const auto& inputs=request.at("entries");
    if(ring.ids.size()!=1||!inputs.is_array()||inputs.size()!=(cubic?4u:3u)||
       ring.context.complex()||ring.context.approximate())
        throw Error(1,cubic?"Use exact rational functions [a;b;c;d] of one real parameter for a*x^3+b*x^2+c*x+d.":
                            "Use exact rational functions [a;b;c] of one real parameter for a*x^2+b*x+c.");

    const auto point = exactCasePoint(ring, request, 1);
    std::vector<Expr> coefficients;
    for (const auto& input : inputs) {
        const auto entry = ring.context.parse(conditional::text(input));
        if (ring.context.approximate() || !ring.context.exact(entry))
            throw Error(1, "Root classification requires exact coefficients.");
        coefficients.push_back(entry);
    }
    auto& context=ring.context;
    std::vector<Ring::Fraction> sampleCoefficients;
    if(cubic) {
        for(const auto& coefficient:coefficients)
            sampleCoefficients.push_back(ring.fraction(expressionGraph(context,coefficient)));
        addCubicTests(context,coefficients);
    } else {
        coefficients.push_back(context.sub(context.pow(coefficients[1],2),
            context.mul(context.mul(context.integer(4),coefficients[0]),coefficients[2])));
    }

    feasibility::SignTable table(ring);
    std::vector<feasibility::Atom> tests;
    for (const auto& coefficient : coefficients)
        tests.push_back(table.compile({{{"eq",expressionGraph(context,coefficient)}},false,false}));
    feasibility::SourceAtom sourceDomain{{},false,true};
    auto sourceConditions = Json::array();
    for (const auto& condition : context.conditions()) {
        sourceDomain.tests.emplace_back(conditional::guardRelation(condition.relation),
                                        expressionGraph(context,condition.expression));
        sourceConditions.push_back({{"relation",condition.relation},{"expression",context.source(condition.expression)}});
    }
    sourceDomain.tests.emplace_back("defined",expressionGraph(context,context.integer(0)));
    const auto domain = table.compile(sourceDomain);

    auto report = status("exact_sturm_root_count_partition",
                         point ? "complete_at_supplied_rational_parameter" : "complete_univariate_real_parameter");
    report["evidence"] = "exact_sign_cell_root_counts";
    report["specialized"] = point.has_value();
    report["parameter"] = ring.ids.front();
    report["projection_polynomial"] = table.isolatingPolynomial();
    report["source_conditions"] = std::move(sourceConditions);
    report["conditions"] = Json::array();
    report["entries"] = Json::array();
    report["cells"] = Json::array();
    auto samples = Json::array();
    std::string summary;
    std::size_t sampleChecks=0;

    const auto append = [&](Json cell,const std::vector<int>& signs) {
        const auto count=cubic?cubicCountsAt(tests,domain,signs):countsAt(tests,domain,signs);
        if(cubic&&cell.at("kind")=="rational"&&count.degree!=excluded) {
            checkCubicSample(ring,sampleCoefficients,Rational(cell.at("sample").get<std::string>()),count);
            cell["sturm_count_checked"]=true;
            ++sampleChecks;
        }
        const auto index = report["cells"].size()+1;
        const bool admitted = count.degree != excluded;
        cell["row"] = index;
        cell["classification"] = count.kind;
        cell["distinct_real_roots"] = count.real >= 0 ? Json(count.real) : Json();
        cell["distinct_complex_roots"] = count.complex >= 0 ? Json(count.complex) : Json();
        cell["maximum_multiplicity"] = count.multiplicity >= 0 ? Json(count.multiplicity) : Json();
        cell["admitted"] = admitted;
        for (const auto value : {count.degree,count.real,count.complex,count.multiplicity,admitted ? 1 : 0})
            report["entries"].push_back(std::to_string(value));

        if (!summary.empty()) summary += '\n';
        if (cell.at("kind")=="rational") {
            samples.push_back(std::to_string(index));
            samples.push_back(cell.at("sample"));
            summary += point ? "At " : "Sample ";
            summary += cell.at("sample").get<std::string>() + ". ";
        } else {
            summary += "Unique parameter root in ("+cell.at("lower").get<std::string>()+", "+
                cell.at("upper").get<std::string>()+"). ";
        }
        summary += describe(count);
        report["cells"].push_back(std::move(cell));
    };
    if (point) append({{"kind","rational"},{"sample",point->front().str()}},table.at(point->front()));
    else table.visitCells(append);
    report["rows"] = report["cells"].size();
    report["columns"] = 5;
    report["rational_samples"] = {{"rows",samples.size()/2},{"columns",2},{"entries",std::move(samples)}};
    if(cubic)report["sample_checks"]=sampleChecks;
    report["text"] = std::move(summary);
    return report;
}

} // namespace root_partition

