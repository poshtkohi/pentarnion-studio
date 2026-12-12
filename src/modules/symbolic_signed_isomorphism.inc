// Included after the exact isomorphism verifier.

class SignedCoefficients {
public:
    int code(ScalarContext& context, const Expr& coefficient) {
        if (context.isZero(coefficient)) return 0;
        auto serialized = context.source(coefficient);
        if (const auto found = codes_.find(serialized); found != codes_.end()) return found->second;
        codes_.emplace(std::move(serialized), next_);
        codes_.emplace(context.source(context.neg(coefficient)), -next_);
        return next_++;
    }

private:
    std::map<std::string,int> codes_;
    int next_ = 1;
};

struct SignedPermutationTable {
    const std::size_t dimension;
    std::vector<int> coefficients;
    std::vector<std::vector<int>> magnitudes;
    std::vector<int> unit;

    SignedPermutationTable(ScalarContext& context, const Table& table, const Vector& declaredUnit,
                           SignedCoefficients& codes)
        : dimension(table.dimension()), coefficients(dimension*dimension*dimension),
          magnitudes(dimension*dimension) {
        for (std::size_t left = 0; left < dimension; ++left)
            for (std::size_t right = 0; right < dimension; ++right) {
                auto& profile = magnitudes[left*dimension+right];
                for (const auto& term : table.product(left,right)) {
                    const auto id = codes.code(context,term.value);
                    coefficients[(left*dimension+right)*dimension+term.output] = id;
                    profile.push_back(std::abs(id));
                }
                std::sort(profile.begin(),profile.end());
            }
        for (const auto& entry : declaredUnit) unit.push_back(codes.code(context,entry));
    }

    int product(std::size_t left, std::size_t right, std::size_t output) const {
        return coefficients[(left*dimension+right)*dimension+output];
    }
};

class SignedPermutationSearch {
public:
    SignedPermutationSearch(ScalarContext& context, const SignedPermutationTable& source,
                            const SignedPermutationTable& target, std::size_t limit)
        : context_(context), source_(source), target_(target), limit_(limit),
          permutation_(source.dimension), signs_(source.dimension),
          used_(source.dimension) {}

    bool find(std::size_t next = 0) {
        const auto n = source_.dimension;
        if (next == n) return true;
        for (std::size_t target = 0; target < n; ++target) {
            if (used_[target]) continue;
            permutation_[next] = target;
            used_[target] = true;
            for (const auto sign : {1,-1}) {
                if (tested_ == limit_) {
                    limited_ = true;
                    return false;
                }
                ++tested_;
                context_.tick();
                signs_[next] = sign;
                if (consistent(next) && find(next+1)) return true;
                if (limited_) return false;
            }
            used_[target] = false;
        }
        return false;
    }

    Json matrix() const {
        const auto n = source_.dimension;
        std::vector<std::string> matrix(n*n,"0");
        for (std::size_t i = 0; i < n; ++i)
            matrix[permutation_[i]*n+i] = std::to_string(signs_[i]);
        return matrix;
    }

    std::size_t tested() const { return tested_; }
    bool limited() const { return limited_; }

private:
    ScalarContext& context_;
    const SignedPermutationTable& source_;
    const SignedPermutationTable& target_;
    const std::size_t limit_;
    std::vector<std::size_t> permutation_;
    std::vector<int> signs_;
    std::vector<bool> used_;
    std::size_t tested_ = 0;
    bool limited_ = false;

    bool consistent(std::size_t next) const {
        const auto n = source_.dimension;
        if (!source_.unit.empty() && !target_.unit.empty() &&
            signs_[next]*source_.unit[next] != target_.unit[permutation_[next]])
            return false;
        for (std::size_t left = 0; left <= next; ++left)
            for (std::size_t right = 0; right <= next; ++right) {
                const auto p = permutation_[left], q = permutation_[right];
                // All coefficients must be preserved up to sign. For assigned
                // input slots this comparison also includes unassigned outputs.
                const bool newInput = left == next || right == next;
                if (newInput && source_.magnitudes[left*n+right] != target_.magnitudes[p*n+q])
                    return false;
                // Previously assigned triples already passed this exact equation.
                for (std::size_t output = newInput ? 0 : next; output <= next; ++output)
                    if (signs_[output]*source_.product(left,right,output) !=
                        signs_[left]*signs_[right]*target_.product(p,q,permutation_[output]))
                        return false;
            }
        return true;
    }
};

Json searchSignedIsomorphism(ScalarContext& context, const Json& request) {
    constexpr std::string_view scope = "signed_permutation";
    if (request.at("search_scope") != scope)
        throw Error(1,"Isomorphism search requires the explicitly selected signed_permutation scope.");
    const auto limit = request.value("max_nodes",std::size_t{50000});
    if (limit < 1 || limit > 100000)
        throw Error(1,"Isomorphism search max_nodes must be from 1 through 100000.");
    const auto& sourceData = request.at("source");
    const auto& targetData = request.at("target");
    const auto ns = sourceData.at("dimension").get<std::size_t>();
    const auto nt = targetData.at("dimension").get<std::size_t>();
    if (!ns || !nt || ns > 8 || nt > 8)
        throw Error(7,"Exact isomorphism search supports algebra dimensions 1 through 8.");
    if (context.complex() || context.approximate() || !context.conditions().empty() ||
        sourceData.at("coefficient_domain") != "rational" || targetData.at("coefficient_domain") != "rational")
        throw Error(1,"Exact isomorphism search requires two exact rational algebra tables.");

    Json result{{"execution","completed"},{"representation","exact_isomorphism_search"},
        {"source_algebra_id",sourceData.at("algebra_id")},{"target_algebra_id",targetData.at("algebra_id")},
        {"conditions",Json::array()},{"tested_nodes",0},{"max_nodes",limit},{"search_scope",scope},
        {"invertible",false},{"products_verified",0}};
    if (ns != nt) {
        result["outcome"]="dimension_mismatch";
        result["verification"]="exact_dimension_obstruction";
        result["evidence"]="exact_dimension_obstruction";
        result["coverage"]="all_linear_isomorphisms";
        result["diagnostic"]="The two algebras have different dimensions.";
        return result;
    }

    const Table source(context,sourceData), target(context,targetData);
    const auto sourceUnit = readIsomorphismUnit(context,sourceData,ns);
    const auto targetUnit = readIsomorphismUnit(context,targetData,nt);
    if (!sourceUnit.empty()) checkIsomorphismUnit(context,source,sourceUnit);
    if (!targetUnit.empty()) checkIsomorphismUnit(context,target,targetUnit);
    SignedCoefficients codes;
    const SignedPermutationTable first(context,source,sourceUnit,codes);
    const SignedPermutationTable second(context,target,targetUnit,codes);
    SignedPermutationSearch search(context,first,second,limit);
    if (search.find()) {
        auto candidate = request;
        candidate["point"] = search.matrix();
        result = verifyIsomorphism(context,candidate);
        if (result.at("outcome") != "certified_isomorphism")
            throw Error(4,"A signed permutation candidate failed exact isomorphism verification.");
        result["coverage"]="witness_in_signed_permutations";
        result["max_nodes"]=limit;
        result["search_scope"]=scope;
    } else if (search.limited()) {
        result["execution"]="partial";
        result["outcome"]="search_limit";
        result["coverage"]="unresolved_signed_permutation_search";
        result["verification"]="unchecked";
        result["evidence"]="unchecked";
        result["diagnostic"]="The search reached max_nodes before resolving the signed-permutation scope.";
    } else {
        result["outcome"]="no_signed_permutation_isomorphism";
        result["coverage"]="complete_within_signed_permutations";
        result["verification"]="exact_finite_search_exhausted";
        result["evidence"]="exact_exhaustion_in_declared_scope";
        result["diagnostic"]="The exact search found no isomorphism within the signed coordinate permutations.";
    }
    result["tested_nodes"]=search.tested();
    return result;
}
