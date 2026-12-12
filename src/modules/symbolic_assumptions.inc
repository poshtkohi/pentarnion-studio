// Primitive guards restrict these disjoint scalar classes. An ordered guard
// also asserts reality when the containing expression uses a complex domain.
constexpr unsigned negativeSign = 1;
constexpr unsigned zeroSign = 2;
constexpr unsigned positiveSign = 4;
constexpr unsigned nonrealSign = 8;
constexpr unsigned realSigns = negativeSign | zeroSign | positiveSign;
constexpr unsigned allSigns = realSigns | nonrealSign;

unsigned reflectedSigns(unsigned signs, bool reflect) {
    if (!reflect) return signs;
    return (signs & (zeroSign | nonrealSign)) |
        ((signs & negativeSign) ? positiveSign : 0) |
        ((signs & positiveSign) ? negativeSign : 0);
}

unsigned guardSigns(std::string_view relation) {
    if (relation == "positive") return positiveSign;
    if (relation == "nonnegative") return positiveSign | zeroSign;
    if (relation == "nonzero") return negativeSign | positiveSign | nonrealSign;
    if (relation == "branch") return positiveSign | nonrealSign;
    throw Error(1, "Unsupported symbolic domain condition: " + std::string(relation));
}

struct SignExpression {
    std::string key;
    bool reflected;
};

SignExpression signExpression(const Expr& expression) {
    if (expression->kind != Kind::product || expression->children.front()->kind != Kind::rational)
        return {expression->key, false};
    const auto& coefficient = expression->children.front();
    const bool reflected = coefficient->value < 0;
    if (expression->children.size() == 2) return {expression->children.back()->key, reflected};
    // The key of the product already contains the canonical ordering of its factors.
    return {"(" + expression->key.substr(coefficient->key.size() + 2), reflected};
}

struct AffineExpression {
    std::string_view variable;
    Rational zero;
    bool reflected;
};

std::optional<AffineExpression> affineExpression(const Expr& expression) {
    if (expression->kind == Kind::product && expression->children.size() == 2 &&
        expression->children.front()->kind == Kind::rational &&
        expression->children.back()->kind == Kind::sum) {
        auto affine = affineExpression(expression->children.back());
        if (affine && expression->children.front()->value < 0) affine->reflected = !affine->reflected;
        return affine;
    }
    const Expr* linear = &expression;
    Rational offset = 0;
    if (expression->kind == Kind::sum) {
        if (expression->children.size() != 2 || expression->children.front()->kind != Kind::rational)
            return {};
        offset = expression->children.front()->value;
        linear = &expression->children.back();
    }
    Rational slope = 1;
    if ((*linear)->kind == Kind::product) {
        const auto& children = (*linear)->children;
        if (children.size() != 2 || children.front()->kind != Kind::rational)
            return {};
        slope = children.front()->value;
        linear = &children.back();
    }
    if ((*linear)->kind != Kind::variable) return {};
    return AffineExpression{(*linear)->name, -offset/slope, slope < 0};
}

struct AffineBound {
    Rational value;
    bool closed;
};

struct AffineRestrictions {
    // Bounds and exclusions describe real values. Branch and nonzero guards
    // alone can still admit nonreal values in a complex context.
    std::optional<AffineBound> lower, upper;
    std::set<Rational> excluded;
    bool real = false;

    unsigned signs(const AffineExpression& expression) const {
        unsigned admissible = real ? realSigns : allSigns;
        if (lower && lower->value >= expression.zero) {
            admissible &= ~negativeSign;
            if (lower->value > expression.zero || !lower->closed) admissible &= ~zeroSign;
        }
        if (upper && upper->value <= expression.zero) {
            admissible &= ~positiveSign;
            if (upper->value < expression.zero || !upper->closed) admissible &= ~zeroSign;
        }
        if ((admissible & zeroSign) && excluded.contains(expression.zero)) admissible &= ~zeroSign;
        return reflectedSigns(admissible, expression.reflected);
    }

    bool restrict(const AffineExpression& expression, unsigned admissible, bool realContext) {
        auto least = lower;
        auto greatest = upper;
        const bool requiresReal = real || realContext || !(admissible & nonrealSign);
        const auto atZero = reflectedSigns(admissible, expression.reflected) & realSigns;
        const auto& root = expression.zero;
        const bool closed = (atZero & zeroSign) != 0;
        const bool excludesRoot = atZero == (negativeSign | positiveSign);

        if (!(atZero & negativeSign) &&
            (!least || root > least->value || (root == least->value && !closed)))
            least = AffineBound{root, closed};
        if (!(atZero & positiveSign) &&
            (!greatest || root < greatest->value || (root == greatest->value && !closed)))
            greatest = AffineBound{root, closed};

        if (requiresReal && least && greatest) {
            if (least->value > greatest->value) return false;
            if (least->value == greatest->value &&
                (!least->closed || !greatest->closed || excluded.contains(least->value) ||
                 (excludesRoot && root == least->value))) return false;
        }
        lower = std::move(least);
        upper = std::move(greatest);
        if (excludesRoot) excluded.insert(root);
        real = requiresReal;
        return true;
    }
};

unsigned intrinsicSigns(const Expr& expression, bool realContext) {
    if (expression->kind == Kind::rational)
        return expression->value < 0 ? negativeSign : expression->value > 0 ? positiveSign : zeroSign;
    if (expression->kind == Kind::pi) return positiveSign;
    if (expression->kind == Kind::imaginary) return nonrealSign;
    if (expression->kind == Kind::function &&
        (expression->name == "abs" || (realContext && expression->name == "sqrt")))
        return positiveSign | zeroSign;
    if (realContext && expression->kind == Kind::power && expression->exponent % 2 == 0)
        return positiveSign | zeroSign;
    return realContext ? realSigns : allSigns;
}
