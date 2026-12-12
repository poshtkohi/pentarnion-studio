// All coordinates are compared before encoding their equality classes.
namespace finite_shapley {
using namespace quadratic_field;

constexpr std::size_t maxInputs=12,maxRows=256;
using Key=std::array<std::size_t,maxInputs>;

struct Atom {
    Number mass,response,weightedCentered;
};

struct Moments {
    Number mass,weightedCentered;
};

void allocateExplainedVariance(Field& exact,const std::vector<Number>& explained,const Number& variance,
                               ExactMatrix& contributions,ExactMatrix& effects) {
    const auto inputs=contributions.rows;
    const auto subsetCount=explained.size();
    std::vector<std::size_t> binomial(inputs,1);
    for(std::size_t k=1;k<inputs;++k)binomial[k]=binomial[k-1]*(inputs-k)/k;
    Number sum,normalizedSum;
    for(std::size_t col=0;col<inputs;++col) {
        const auto bit=std::size_t{1}<<col;
        Number effect;
        for(std::size_t mask=0;mask<subsetCount;++mask) {
            if((mask&bit)!=0)continue;
            const auto gain=exact.add(explained[mask|bit],exact.negate(explained[mask]));
            if(gain.scalar<0)throw Error(4,"Exact explained variance decreased on a larger subset.");
            const Number denominator{inputs*binomial[std::popcount(mask)],0};
            effect=exact.add(effect,exact.divide(gain,denominator));
        }
        contributions(col,0)=effect;
        effects(col,0)=exact.divide(effect,variance);
        sum=exact.add(sum,effect);
        normalizedSum=exact.add(normalizedSum,effects(col,0));
    }
    if(sum!=variance||normalizedSum!=Number{1,0})
        throw Error(4,"Exact Shapley effects failed the variance attribution identity.");
}

Json compute(ScalarContext& context,const Json& request) {
    const auto rows=request.at("rows").get<std::size_t>();
    const auto inputs=request.at("columns").get<std::size_t>();
    if(context.complex()||context.approximate()||!context.conditions().empty()||rows<1||rows>maxRows||
       inputs<1||inputs>maxInputs)
        throw Error(1,"Finite Shapley effects need exact rational data with up to 256 rows and 12 inputs.");

    Field exact(context);
    const auto coordinates=exactMatrixInput(readInputs(context,exact,request.at("entries"),{},maxRows*maxInputs),rows,inputs);
    const auto weights=exactMatrixInput(readInputs(context,exact,request.at("weights"),{},maxRows),rows,1);
    const auto response=exactMatrixInput(readInputs(context,exact,request.at("response"),{},maxRows),rows,1);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Finite Shapley support, weights and response must be unconditional exact rational data.");
    std::vector<std::map<Rational,std::size_t>> labels(inputs);
    std::map<Key,Atom> support;
    Number mass,moment;
    std::size_t zeroWeights=0;
    for(std::size_t row=0;row<rows;++row) {
        context.tick(inputs+1);
        const auto& weight=weights(row,0);
        if(weight.scalar<0)throw Error(1,"Finite Shapley weights must be nonnegative.");
        if(weight.scalar==0) {
            ++zeroWeights;
            continue;
        }
        Key key{};
        for(std::size_t col=0;col<inputs;++col) {
            auto& lookup=labels[col];
            key[col]=lookup.try_emplace(coordinates(row,col).scalar,lookup.size()+1).first->second;
        }
        const auto& y=response(row,0);
        auto [at,inserted]=support.try_emplace(key,Atom{{},y,{}});
        if(!inserted&&at->second.response!=y)
            throw Error(1,"One positive-mass input row has more than one supplied response.");
        at->second.mass=exact.add(at->second.mass,weight);
        mass=exact.add(mass,weight);
        moment=exact.add(moment,exact.multiply(weight,y));
    }
    if(mass.scalar==0)throw Error(1,"Finite Shapley weights must have positive total mass.");
    const auto mean=exact.divide(moment,mass);
    Number centeredMoment;
    for(auto& [key,atom]:support) {
        (void)key;
        const auto centered=exact.add(atom.response,exact.negate(mean));
        atom.weightedCentered=exact.multiply(atom.mass,centered);
        centeredMoment=exact.add(centeredMoment,exact.multiply(atom.weightedCentered,centered));
    }
    const auto variance=exact.divide(centeredMoment,mass);
    const bool normalized=variance.scalar!=0;
    if(variance.scalar<0)throw Error(4,"The exact finite response variance must be nonnegative.");

    const std::size_t subsetCount=std::size_t{1}<<inputs;
    ExactMatrix contributions(inputs,1),effects(inputs,normalized?1:0);
    if(normalized) {
        std::vector<Number> explained(subsetCount);
        for(std::size_t mask=0;mask<subsetCount;++mask) {
            std::map<Key,Moments> groups;
            for(const auto& [key,atom]:support) {
                context.tick(inputs+1);
                Key subset{};
                for(std::size_t col=0;col<inputs;++col)
                    if((mask&(std::size_t{1}<<col))!=0)subset[col]=key[col];
                auto& group=groups[subset];
                group.mass=exact.add(group.mass,atom.mass);
                group.weightedCentered=exact.add(group.weightedCentered,atom.weightedCentered);
            }
            Number conditional;
            for(const auto& [key,group]:groups) {
                (void)key;
                const auto square=exact.multiply(group.weightedCentered,group.weightedCentered);
                conditional=exact.add(conditional,exact.divide(square,group.mass));
            }
            explained[mask]=exact.divide(conditional,mass);
        }
        if(explained.front()!=Number{}||explained.back()!=variance)
            throw Error(4,"The finite conditional variances failed the verified empty and full subset identities.");

        allocateExplainedVariance(exact,explained,variance,contributions,effects);
    }
    auto result=exactMatrixRepresentation(context,exact,effects);
    result.update(Json{{"execution","completed"},{"representation","exact_finite_shapley_effects"},
        {"coverage","complete_for_declared_scope"},{"evidence","exact_identity_checked"},
        {"verification","exact_conditional_variances_checked"},{"coefficient_domain","rational"},
        {"outcome",normalized?"attributed":"constant_response"},{"has_effects",normalized?1:0},
        {"response_mean",mean.scalar.str()},{"response_variance",variance.scalar.str()},
        {"input_count",inputs},{"support_size",support.size()},{"subset_count",subsetCount},
        {"subsets_evaluated",normalized?subsetCount:0},{"zero_weight_rows",zeroWeights},
        {"variance_contributions",exactMatrixRepresentation(context,exact,contributions)},
        {"text",normalized?"Exact conditional variance contributions sum to the supplied response variance.":
                           "The response is constant on the positive-mass support. Normalized effects are undefined."}});
    return result;
}
} // namespace finite_shapley
