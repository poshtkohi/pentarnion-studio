#include "penta/expression.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id = std::size_t;
constexpr Id maxSymbols = 128, maxStack = 64;
enum class Op {
    Number, Symbol, Add, Subtract, Multiply, Divide, Power, Hypot, Atan2,
    Negative, Sin, Cos, Tan, Asin, Acos, Atan, Sinh, Cosh, Tanh, Asinh, Acosh, Atanh,
    Exp, Expm1, Log, Log10, Log2, Log1p, Sqrt, Cbrt, Erf, Erfc
};
bool binary(Op op) { return op >= Op::Add && op <= Op::Atan2; }

struct Function { std::string_view name; Op op; };
constexpr Function functions[] = {
    {"sin",Op::Sin}, {"cos",Op::Cos}, {"tan",Op::Tan},
    {"asin",Op::Asin}, {"acos",Op::Acos}, {"atan",Op::Atan},
    {"sinh",Op::Sinh}, {"cosh",Op::Cosh}, {"tanh",Op::Tanh},
    {"asinh",Op::Asinh}, {"acosh",Op::Acosh}, {"atanh",Op::Atanh},
    {"exp",Op::Exp}, {"expm1",Op::Expm1}, {"log",Op::Log}, {"ln",Op::Log},
    {"log10",Op::Log10}, {"log2",Op::Log2}, {"log1p",Op::Log1p},
    {"sqrt",Op::Sqrt}, {"cbrt",Op::Cbrt}, {"erf",Op::Erf}, {"erfc",Op::Erfc},
    {"pow",Op::Power}, {"hypot",Op::Hypot}, {"atan2",Op::Atan2}
};
const Function* function(std::string_view name) {
    for (const auto& f : functions) if (name == f.name) return &f;
    return nullptr;
}

bool start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool identifier(char c) { return start(c) || digit(c); }

struct Instruction {
    Op op;
    Id position;
    double number = 0;
    Id index = 0;
};

// Parse once into postfix instructions. Only referenced symbols occupy
// derivative slots. No source text or user-provided objects survive compilation.
class Compiler {
    std::string_view text;
    const std::vector<std::string>& names;
    std::vector<Instruction>& code;
    std::vector<Id>& used;
    Id pos = 0, stack = 0;

    [[noreturn]] void error(const std::string& message) const {
        throw std::invalid_argument(message + " at expression byte " + std::to_string(pos+1) + ".");
    }
    void skip() {
        while (pos < text.size() && (text[pos] == ' ' || (text[pos] >= '\t' && text[pos] <= '\r'))) ++pos;
    }
    bool take(char c) {
        skip();
        if (pos == text.size() || text[pos] != c) return false;
        ++pos;
        return true;
    }
    void emit(Instruction instruction) {
        if (code.size() >= 1024) error("More than 1024 expression instructions");
        if (instruction.op == Op::Number || instruction.op == Op::Symbol) {
            if (++stack > maxStack) error("More than 64 pending operands");
        } else if (binary(instruction.op)) --stack;
        code.push_back(instruction);
    }
    void primary(unsigned depth) {
        if (take('(')) {
            sum(depth+1);
            if (!take(')')) error("Expected ')'");
            return;
        }
        if (pos == text.size()) error("Expected a value");
        const auto begin = pos;
        if (digit(text[pos]) || text[pos] == '.') {
            double x = 0;
            const auto result = std::from_chars(text.data()+pos,text.data()+text.size(),x);
            if (result.ec != std::errc{} || !std::isfinite(x)) error("Invalid or out-of-range number");
            pos = static_cast<Id>(result.ptr-text.data());
            emit({Op::Number,begin,x});
            return;
        }
        if (!start(text[pos])) error("Expected a number, identifier or '('");
        while (pos < text.size() && identifier(text[pos])) ++pos;
        const auto name = text.substr(begin,pos-begin);
        if (const auto* f = function(name)) {
            if (!take('(')) error("Expected '(' after " + std::string(name));
            sum(depth+1);
            if (binary(f->op)) {
                if (!take(',')) error("Expected two arguments for " + std::string(name));
                sum(depth+1);
            }
            if (!take(')')) error("Expected ')' after arguments of " + std::string(name));
            emit({f->op,begin});
            return;
        }
        if (take('(')) error("Unknown function '" + std::string(name) + "'");
        if (name == "pi") {
            emit({Op::Number,begin,std::numbers::pi});
            return;
        }
        const auto it = std::find(names.begin(),names.end(),name);
        if (it == names.end()) error("Unknown symbol '" + std::string(name) + "'");
        const Id id = static_cast<Id>(it-names.begin());
        if (std::find(used.begin(),used.end(),id) == used.end()) used.push_back(id);
        emit({Op::Symbol,begin,0,id});
    }
    // Studio precedence. Powers associate to the right and bind above signs.
    void unary(unsigned depth) {
        if (depth > 64) error("Expression nesting exceeds 64");
        if (take('+')) return unary(depth+1);
        if (take('-')) {
            const auto at = pos-1;
            unary(depth+1);
            emit({Op::Negative,at});
            return;
        }
        primary(depth);
        if (take('^')) {
            const auto at = pos-1;
            unary(depth+1);
            emit({Op::Power,at});
        }
    }
    void product(unsigned depth) {
        unary(depth);
        while (take('*') || take('/')) {
            const auto at = pos-1;
            unary(depth);
            emit({text[at] == '*' ? Op::Multiply : Op::Divide,at});
        }
    }
    void sum(unsigned depth) {
        product(depth);
        while (take('+') || take('-')) {
            const auto at = pos-1;
            product(depth);
            emit({text[at] == '+' ? Op::Add : Op::Subtract,at});
        }
    }

public:
    Compiler(std::string_view source, const std::vector<std::string>& symbols,
             std::vector<Instruction>& output, std::vector<Id>& dependencies)
        : text(source), names(symbols), code(output), used(dependencies) {}

    void compile() {
        if (text.size() > 4096) error("Expression exceeds 4096 bytes");
        if (names.size() > maxSymbols) error("More than 128 symbols");
        for (auto it = names.begin(); it != names.end(); ++it) {
            const auto& name = *it;
            if (name.empty() || name.size() > 64 || !start(name.front()) ||
                !std::all_of(name.begin(),name.end(),identifier))
                throw std::invalid_argument("Expected a symbol identifier of 1 to 64 ASCII bytes.");
            if (name == "pi" || function(name) || std::find(names.begin(),it,name) != it)
                throw std::invalid_argument("Duplicate or reserved expression symbol '" + name + "'.");
        }
        sum(0);
        if (pos != text.size()) error("Unexpected input, use explicit operators");
    }
};

[[noreturn]] void domain(const Instruction& op, const char* message) {
    throw std::domain_error(std::string(message) + " at expression byte " + std::to_string(op.position+1) + ".");
}

struct Slot {
    double value;
    bool active;
    std::array<double,maxSymbols> gradient;
};

void unary(const Instruction& op, Slot& a, Id n) {
    const double x = a.value;
    const long double t = x;
    const bool diff = a.active;
    double v = 0;
    long double slope = 0;
    switch (op.op) {
    case Op::Negative: v = -x; slope = -1; break;
    case Op::Sin: v = std::sin(x); if (diff) slope = std::cos(x); break;
    case Op::Cos: v = std::cos(x); if (diff) slope = -std::sin(x); break;
    case Op::Tan: v = std::tan(x); slope = 1 + static_cast<long double>(v)*v; break;
    case Op::Asin: case Op::Acos:
        if (std::abs(x) > 1 || (diff && std::abs(x) == 1)) domain(op,"Invalid inverse circular value or derivative");
        v = op.op == Op::Asin ? std::asin(x) : std::acos(x);
        if (diff) slope = (op.op == Op::Asin ? 1 : -1)/std::sqrt((1-t)*(1+t));
        break;
    case Op::Atan: v = std::atan(x); if (diff) slope = 1/(1+t*t); break;
    case Op::Sinh: v = std::sinh(x); if (diff) slope = std::cosh(x); break;
    case Op::Cosh: v = std::cosh(x); if (diff) slope = std::sinh(x); break;
    case Op::Tanh:
        v = std::tanh(x);
        if (diff) {
            // 1-tanh(x)^2 loses the entire derivative near saturation.
            const long double e = std::exp(-2*std::abs(t));
            slope = 4*e/((1+e)*(1+e));
        }
        break;
    case Op::Asinh: v = std::asinh(x); if (diff) slope = 1/std::hypot(t,1.L); break;
    case Op::Acosh:
        if (x < 1 || (diff && x == 1)) domain(op,"Invalid acosh value or derivative");
        v = std::acosh(x);
        if (diff) slope = 1/(std::sqrt(t-1)*std::sqrt(t+1));
        break;
    case Op::Atanh:
        if (std::abs(x) >= 1) domain(op,"atanh requires magnitude below one");
        v = std::atanh(x);
        if (diff) slope = 1/((1-t)*(1+t));
        break;
    case Op::Exp: v = std::exp(x); slope = v; break;
    case Op::Expm1: v = std::expm1(x); if (diff) slope = std::exp(x); break;
    case Op::Log: case Op::Log2: case Op::Log10:
        if (x <= 0) domain(op,"Logarithm requires a positive argument");
        if (op.op == Op::Log) { v = std::log(x); if (diff) slope = 1/t; }
        if (op.op == Op::Log2) { v = std::log2(x); if (diff) slope = std::numbers::log2e_v<long double>/t; }
        if (op.op == Op::Log10) { v = std::log10(x); if (diff) slope = std::numbers::log10e_v<long double>/t; }
        break;
    case Op::Log1p:
        if (x <= -1) domain(op,"log1p requires an argument above -1");
        v = std::log1p(x);
        if (diff) slope = 1/(1+t);
        break;
    case Op::Sqrt:
        if (x < 0 || (diff && x == 0)) domain(op,"Invalid sqrt value or derivative");
        v = std::sqrt(x);
        if (diff) slope = 0.5L/v;
        break;
    case Op::Cbrt:
        if (diff && x == 0) domain(op,"Singular cbrt derivative");
        v = std::cbrt(x);
        if (diff) slope = 1/(3.L*v*v);
        break;
    case Op::Erf: case Op::Erfc:
        v = op.op == Op::Erf ? std::erf(x) : std::erfc(x);
        if (diff) slope = (op.op == Op::Erf ? 2 : -2)*std::numbers::inv_sqrtpi_v<long double>*std::exp(-t*t);
        break;
    default: throw std::logic_error("Invalid unary instruction.");
    }
    if (!std::isfinite(v)) domain(op,"Nonfinite function result");
    a.value = v;
    if (diff) for (Id j=0; j<n; ++j) {
        a.gradient[j] = static_cast<double>(slope*a.gradient[j]);
        if (!std::isfinite(a.gradient[j])) domain(op,"Nonfinite function derivative");
    }
}

void combine(const Instruction& op, Slot& a, const Slot& b, Id n) {
    const double x = a.value, y = b.value;
    const bool diff = a.active || b.active;
    double v = 0;
    long double dx = 0, dy = 0;
    switch (op.op) {
    case Op::Add: v = x+y; dx = dy = 1; break;
    case Op::Subtract: v = x-y; dx = 1; dy = -1; break;
    case Op::Multiply: v = x*y; dx = y; dy = x; break;
    case Op::Divide:
        if (y == 0) domain(op,"Division by zero");
        v = x/y;
        if (diff) { dx = 1.L/y; dy = -dx*v; }
        break;
    case Op::Power:
        if (x < 0 && std::trunc(y) != y) domain(op,"Negative base requires an integer exponent");
        if (x == 0 && y < 0) domain(op,"Zero base with negative exponent");
        if (b.active && x < 0) domain(op,"Variable exponent derivative requires a nonnegative base");
        if (b.active && x == 0 && y == 0) domain(op,"Undefined exponent derivative at zero");
        v = std::pow(x,y);
        // x^0 is the constant polynomial 1. Avoid log(0) and avoid losing
        // a representable slope when the power itself underflows.
        if (a.active && y != 0) {
            if (x == 0) {
                if (y < 1) domain(op,"Singular power derivative at zero");
                dx = y == 1 ? 1 : 0;
            } else if (std::isnormal(v)) {
                dx = static_cast<long double>(v)*y/x;
            } else {
                dx = y*std::pow(static_cast<long double>(x),static_cast<long double>(y)-1);
            }
        }
        if (b.active && x > 0) dy = v*std::log(x);
        break;
    case Op::Hypot:
        v = std::hypot(x,y);
        if (diff) {
            if (v == 0) domain(op,"Undefined hypot derivative at the origin");
            dx = x/v;
            dy = y/v;
        }
        break;
    case Op::Atan2:
        if (x == 0 && y == 0) domain(op,"Undefined atan2 at the origin");
        if (a.active && x == 0 && y < 0) domain(op,"atan2 derivative crosses its branch cut");
        v = std::atan2(x,y);
        if (diff) {
            const auto r = std::hypot(static_cast<long double>(x),static_cast<long double>(y));
            dx = (y/r)/r;
            dy = -(x/r)/r;
        }
        break;
    default: throw std::logic_error("Invalid binary instruction.");
    }
    if (!std::isfinite(v)) domain(op,"Nonfinite arithmetic result");
    a.value = v;
    if (diff) for (Id j=0; j<n; ++j) {
        const auto left = a.active ? dx*a.gradient[j] : 0;
        const auto right = b.active ? dy*b.gradient[j] : 0;
        a.gradient[j] = static_cast<double>(left+right);
        if (!std::isfinite(a.gradient[j])) domain(op,"Nonfinite arithmetic derivative");
    }
    a.active = diff;
}
} // namespace

struct Expression::Program {
    Id width;
    std::vector<Instruction> code;
    std::vector<Id> used;

    Program(std::string_view text, const std::vector<std::string>& symbols) : width(symbols.size()) {
        Compiler(text,symbols,code,used).compile();
        // Compact in symbol-table order so any requested derivative range is
        // contiguous, even when a formula references only a few symbols.
        std::sort(used.begin(),used.end());
        for (auto& op : code) if (op.op == Op::Symbol) op.index = offset(op.index);
    }

    Id offset(Id index) const {
        if (index == 0) return 0;
        if (index == width) return used.size();
        return static_cast<Id>(std::lower_bound(used.begin(),used.end(),index)-used.begin());
    }
};

Expression::Expression(std::string_view text, const std::vector<std::string>& symbols)
    : program_(std::make_shared<const Program>(text,symbols)) {}

bool Expression::uses(Id index) const {
    if (index >= program_->width) throw std::out_of_range("Expression symbol index out of range.");
    const auto& ids = program_->used;
    return std::binary_search(ids.begin(),ids.end(),index);
}

double Expression::evaluate(std::span<const double> values, std::span<double> derivatives) const {
    return evaluate(values,derivatives,0,program_->width);
}

double Expression::evaluate(std::span<const double> values, std::span<double> derivatives,
                            Id firstActive, Id endActive) const {
    const auto& p = *program_;
    if (firstActive > endActive || endActive > p.width)
        throw std::invalid_argument("Invalid active expression symbol range.");
    if (values.size() != p.width || (!derivatives.empty() && derivatives.size() != p.width))
        throw std::invalid_argument("Evaluation array size does not match expression symbol count.");
    for (double x : values) if (!std::isfinite(x)) throw std::domain_error("Nonfinite expression input.");

    // Local storage only. A constant slot needs no derivative initialization.
    std::array<Slot,maxStack> stack;
    Id top = 0;
    const Id first = derivatives.empty() ? 0 : p.offset(firstActive);
    const Id end = derivatives.empty() ? 0 : p.offset(endActive);
    const Id n = end-first;
    for (const auto& op : p.code) {
        if (op.op == Op::Number) {
            auto& a = stack[top++];
            a.value = op.number;
            a.active = false;
        } else if (op.op == Op::Symbol) {
            auto& a = stack[top++];
            a.value = values[p.used[op.index]];
            a.active = op.index >= first && op.index < end;
            if (a.active) {
                std::fill_n(a.gradient.begin(),n,0.);
                a.gradient[op.index-first] = 1;
            }
        } else if (binary(op.op)) {
            combine(op,stack[top-2],stack[top-1],n);
            --top;
        } else unary(op,stack[top-1],n);
    }
    std::fill(derivatives.begin(),derivatives.end(),0.);
    for (Id j=0; j<n; ++j) derivatives[p.used[first+j]] = stack[0].gradient[j];
    return stack[0].value;
}

namespace {
// This path is separate to keep ordinary first-order PDE evaluation light.
// Obtain local slopes from the same instructions and domain checks as evaluate.
constexpr Id maxSecondOrder=8;
struct Jet {
    double v=0;
    bool active=false;
    std::array<double,maxSecondOrder> d{};
    std::array<double,maxSecondOrder*maxSecondOrder> h{};
};

double curvature(Op op,double x,double v,double dx) {
    switch (op) {
    case Op::Negative: return 0;
    case Op::Sin: case Op::Cos: return -v;
    case Op::Tan: return 2*v*dx;
    case Op::Asin: case Op::Acos: return x*dx/((1-x)*(1+x));
    case Op::Atan: return -2*(x*dx)*dx;
    case Op::Sinh: case Op::Cosh: return v;
    case Op::Tanh: return -2*v*dx;
    case Op::Asinh: case Op::Acosh: return -(x*dx)*dx*dx;
    case Op::Atanh: return 2*x*dx*dx;
    case Op::Exp: case Op::Expm1: return dx;
    case Op::Log: case Op::Log10: case Op::Log2: return -dx/x;
    case Op::Log1p: return -dx*dx;
    case Op::Sqrt: return -0.5*dx/x;
    case Op::Cbrt: return -(2./3)*dx/x;
    case Op::Erf: case Op::Erfc: return -2*(x*dx);
    default: throw std::logic_error("Invalid second order instruction.");
    }
}

void propagate(const Instruction& op,Jet& a,const Jet& b,Id n) {
    const double x=a.v,y=b.v;
    Slot l,r;
    l.value=x; l.active=a.active; l.gradient[0]=1; l.gradient[1]=0;
    r.value=y; r.active=b.active; r.gradient[0]=0; r.gradient[1]=1;
    if (binary(op.op)) combine(op,l,r,2);
    else unary(op,l,2);
    const double v=l.value, dx=l.gradient[0], dy=l.gradient[1];
    a.v=v;
    if (!l.active) return;

    double xx=0,xy=0,yy=0;
    switch (op.op) {
    case Op::Add: case Op::Subtract: break;
    case Op::Multiply: xy=1; break;
    case Op::Divide: xy=-dx*dx; yy=-2*dy/y; break;
    case Op::Hypot:
        xx=(y/v)*(y/v)/v; yy=(x/v)*(x/v)/v; xy=-dx*dy/v;
        break;
    case Op::Atan2: {
        const double h=std::hypot(x,y), u=(x/h)/h,w=(y/h)/h;
        xx=-2*u*w; yy=-xx; xy=u*u-w*w;
        break;
    }
    case Op::Power:
        if (a.active && x==0) {
            if ((y>1 && y<2) || (b.active && y<=1)) domain(op,"Singular power curvature at zero");
            if (y==2) xx=2;
        } else if (a.active) xx=dx*(y-1)/x;
        if (b.active && x>0) {
            yy=dy*std::log(x);
            if (a.active) xy=v/x+dx*std::log(x);
        }
        break;
    default: xx=curvature(op.op,x,v,dx);
    }
    for (Id i=0;i<n;++i) for (Id j=0;j<n;++j) {
        auto& hij=a.h[n*i+j];
        hij=dx*hij+dy*b.h[n*i+j]+xx*a.d[i]*a.d[j]+yy*b.d[i]*b.d[j]
            +xy*(a.d[i]*b.d[j]+b.d[i]*a.d[j]);
        if (!std::isfinite(hij)) domain(op,"Nonfinite second derivative");
    }
    for (Id i=0;i<n;++i) {
        a.d[i]=dx*a.d[i]+dy*b.d[i];
        if (!std::isfinite(a.d[i])) domain(op,"Nonfinite first derivative");
    }
    a.active=true;
}
} // namespace

double Expression::secondOrder(std::span<const double> values,std::span<double> gradient,
                               std::span<double> hessian) const {
    const Id n=gradient.size();
    const auto& p=*program_;
    if (values.size()!=p.width || n>maxSecondOrder || n>p.width || hessian.size()!=n*n)
        throw std::invalid_argument("Expected all inputs, up to eight active symbols and a square Hessian.");
    for (double x : values) if (!std::isfinite(x)) throw std::domain_error("Nonfinite expression input.");
    std::array<Jet,maxStack> stack;
    Id top=0;
    for (const auto& op : p.code) {
        if (op.op==Op::Number || op.op==Op::Symbol) {
            auto& a=stack[top++];
            a={};
            if (op.op==Op::Number) a.v=op.number;
            else {
                Id index=p.used[op.index];
                a.v=values[index];
                if (index<n) { a.active=true; a.d[index]=1; }
            }
        } else if (binary(op.op)) {
            propagate(op,stack[top-2],stack[top-1],n);
            --top;
        } else propagate(op,stack[top-1],Jet{},n);
    }
    std::copy_n(stack[0].d.begin(),n,gradient.begin());
    std::copy_n(stack[0].h.begin(),n*n,hessian.begin());
    return stack[0].v;
}
} // namespace penta::mp
