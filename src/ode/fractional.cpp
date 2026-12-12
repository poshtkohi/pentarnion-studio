#include "fractional.hpp"

#include <Eigen/Cholesky>
#include <Eigen/LU>
#include <boost/multiprecision/cpp_int.hpp>
#include <boost/numeric/odeint/stepper/runge_kutta4.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <utility>

namespace penta::ode::fractional {
namespace {
using Matrix = Eigen::Matrix<double,Eigen::Dynamic,Eigen::Dynamic,Eigen::RowMajor>;
using Vector = Eigen::VectorXd;
using Rational = boost::multiprecision::cpp_rational;
using Integer = boost::multiprecision::cpp_int;
constexpr std::size_t maximumSteps=100000, maximumDimension=64;

Rational decimal(std::string_view text) {
    if (text.empty() || text.size()>512) throw Error(ErrorKind::Input,"Invalid bounded fractional-order literal.");
    Integer value=0;
    bool point=false, digit=false;
    int exponent=0;
    std::size_t i=0;
    const bool negative=text.front()=='-';
    if (negative || text.front()=='+') ++i;
    while (i<text.size() && text[i]!='e' && text[i]!='E') {
        const char c=text[i++];
        if (c=='.' && !point) {point=true; continue;}
        if (c<'0'||c>'9') throw Error(ErrorKind::Input,"Invalid decimal fractional order.");
        digit=true;
        value=value*10+(c-'0');
        if (point) --exponent;
    }
    if (!digit) throw Error(ErrorKind::Input,"Missing fractional-order digits.");
    if (i<text.size()) {
        ++i;
        bool minus=false;
        if (i<text.size() && (text[i]=='-'||text[i]=='+')) minus=text[i++]=='-';
        if (i==text.size()) throw Error(ErrorKind::Input,"Missing fractional-order exponent.");
        int magnitude=0;
        for (; i<text.size(); ++i) {
            if (text[i]<'0'||text[i]>'9'||magnitude>4096)
                throw Error(ErrorKind::Input,"Invalid bounded fractional-order exponent.");
            magnitude=magnitude*10+text[i]-'0';
        }
        exponent+=minus?-magnitude:magnitude;
    }
    if (std::abs(exponent)>4096) throw Error(ErrorKind::Input,"Fractional-order exponent exceeds 4096.");
    Integer scale=1;
    for (int k=0;k<std::abs(exponent);++k) scale*=10;
    if (negative) value=-value;
    return exponent<0 ? Rational(value)/scale : Rational(value*scale);
}

bool finite(std::span<const double> values) {
    return std::ranges::all_of(values,[](double x){return std::isfinite(x);});
}
double narrow(long double x) {
    if (!std::isfinite(x) || std::abs(x)>std::numeric_limits<double>::max())
        throw Error(ErrorKind::Arithmetic,"The fractional computation exceeded binary64 range.");
    return static_cast<double>(x);
}

struct Compensated {
    long double sum=0, error=0;
    void add(long double value) {
        const auto term=value-error;
        const auto next=sum+term;
        error=(next-sum)-term;
        sum=next;
    }
};

struct Metric {
    Matrix factor;
    Metric(const Settings& settings,std::size_t n) {
        if (settings.metric.empty()) return;
        if (settings.metric.size()!=n*n || !finite(settings.metric))
            throw Error(ErrorKind::Input,"The Gram metric must be a finite square state-coordinate matrix.");
        Matrix gram=Eigen::Map<const Matrix>(settings.metric.data(),n,n);
        for (std::size_t i=0;i<n;++i) for (std::size_t j=0;j<i;++j) {
            const auto a=gram(i,j),b=gram(j,i),scale=std::max(std::abs(a),std::abs(b));
            if (std::abs(a-b)>16*std::numeric_limits<double>::epsilon()*scale)
                throw Error(ErrorKind::Input,"The Gram metric must be symmetric.");
            gram(i,j)=gram(j,i)=.5*a+.5*b;
        }
        const Eigen::LLT<Matrix> llt(gram);
        if (llt.info()!=Eigen::Success)
            throw Error(ErrorKind::Input,"The Gram metric must be positive definite.");
        factor=llt.matrixU();
        if (!factor.allFinite()) throw Error(ErrorKind::Input,"The Gram factor exceeds numerical range.");
    }
    long double length(std::span<const double> point) const {
        long double value=0;
        for (Eigen::Index i=0;i<factor.rows();++i) {
            Compensated projection;
            for (Eigen::Index j=i;j<factor.cols();++j)
                projection.add(static_cast<long double>(factor(i,j))*point[static_cast<std::size_t>(j)]);
            value=std::hypot(value,projection.sum);
        }
        return value;
    }
    double scaled(const Settings& s,std::span<const double> change,std::span<const double> a,
                  std::span<const double> b) const {
        if (factor.rows())
            return narrow(length(change)/(s.atol+static_cast<long double>(s.rtol)*std::max(length(a),length(b))));
        long double max=0;
        for (std::size_t i=0;i<change.size();++i) {
            auto scale=s.atol+static_cast<long double>(s.rtol)*std::max(std::abs(a[i]),std::abs(b[i]));
            max=std::max(max,std::abs(change[i])/scale);
        }
        return narrow(max);
    }
};

struct Run {
    const Settings& settings;
    const Field& field;
    const Metric& metric;
    Result& result;
    const std::size_t n;
    void charge(std::size_t amount,bool history=false) const {
        if (settings.cancelled&&settings.cancelled()) throw Error(ErrorKind::Cancelled,"Fractional integration cancelled.");
        if (amount>settings.maxWork-result.work) throw Error(ErrorKind::Resource,"Fractional integration exceeded its work allowance.");
        if (settings.charge) settings.charge(amount);
        result.work+=amount;
        if (history) result.historyWork+=amount;
    }

    void evaluate(double time,std::span<const double> state,std::span<double> rhs,
                  std::span<double> jac={}) const {
        charge(n+(jac.empty()?0:n*n));
        if (!finite(state)) throw MathDomain("A fractional trial state is nonfinite.");
        ++result.rhsCalls;
        if (!jac.empty()) ++result.jacobianCalls;
        field(time,state,rhs,jac);
        if (!finite(rhs)||!finite(jac)) throw MathDomain("A fractional field value or Jacobian is nonfinite.");
    }

    void residual(std::span<const double> x,std::span<const double> base,
                  std::span<const double> rhs,long double c,std::span<double> out) const {
        for (std::size_t i=0;i<n;++i)
            out[i]=narrow(static_cast<long double>(x[i])-base[i]-c*rhs[i]);
    }

    bool implicit(double t,std::vector<double>& x,std::span<const double> previous,
                  std::span<const double> base,long double c,std::vector<double>& acceptedRhs) {
        std::vector<double> jac(n*n),res(n),delta(n),candidate(n),trialRhs(n),trialResidual(n);
        const auto scale=[&](const auto& v,const auto& p,const auto& q) {return metric.scaled(settings,v,p,q);};
        for (std::size_t iteration=0;iteration<settings.maxNonlinear;++iteration) {
            ++result.nonlinear;
            try { evaluate(t,x,acceptedRhs,jac); }
            catch (const MathDomain&) {
                if (iteration!=0) throw;
                ++result.rejectedTrials;
                std::copy(previous.begin(),previous.end(),x.begin());
                evaluate(t,x,acceptedRhs,jac);
            }
            residual(x,base,acceptedRhs,c,res);
            const auto error=scale(res,x,base);
            result.residual=error;
            if (error==0) {result.correction=0; return true;}
            charge(n*n*n+n*n);
            Matrix system=Matrix::Identity(n,n);
            for (std::size_t i=0;i<n;++i) for (std::size_t j=0;j<n;++j)
                system(i,j)=narrow(system(i,j)-c*jac[i*n+j]);
            const Eigen::FullPivLU<Matrix> lu(system);
            if (!lu.isInvertible()) {result.status="singular_jacobian";return false;}
            const Vector step=lu.solve(-Eigen::Map<const Vector>(res.data(),n));
            std::copy(step.data(),step.data()+n,delta.begin());
            if (!finite(delta)) {result.status="singular_jacobian";return false;}
            const auto correction=scale(delta,x,base);
            result.correction=correction;
            if (error<=1 && correction<=1) return true;
            bool accepted=false;
            for (std::size_t trial=0;trial<settings.maxDamping;++trial) {
                const auto damping=std::ldexp(1.,-static_cast<int>(trial));
                for (std::size_t i=0;i<n;++i) candidate[i]=std::fma(damping,delta[i],x[i]);
                try {
                    evaluate(t,candidate,trialRhs);
                    residual(candidate,base,trialRhs,c,trialResidual);
                    // Keep the residual weight fixed during each line search.
                    // Recompute the accuracy test at the accepted state.
                    if (scale(trialResidual,x,base)<error) {
                        const auto trialError=scale(trialResidual,candidate,base);
                        for (std::size_t i=0;i<n;++i) delta[i]=candidate[i]-x[i];
                        const auto trialCorrection=scale(delta,candidate,x);
                        x.swap(candidate);
                        acceptedRhs.swap(trialRhs);
                        result.residual=trialError;
                        result.correction=trialCorrection;
                        if (trialError==0 || (trialError<=1 && trialCorrection<=1)) return true;
                        accepted=true;
                        break;
                    }
                } catch (const MathDomain&) {
                    // Mathematically invalid trials may be damped.
                }
                ++result.rejectedTrials;
            }
            if (!accepted) {result.status="line_search_failed";return false;}
        }
        result.status="nonlinear_iteration_limit";
        return false;
    }
};
}

double parseOrder(std::string_view exact) {
    const auto separator=exact.find('/');
    auto value=decimal(exact.substr(0,separator));
    if (separator!=std::string_view::npos) {
        const auto denominator=decimal(exact.substr(separator+1));
        if (denominator==0) throw Error(ErrorKind::Input,"A fractional order cannot have a zero denominator.");
        value/=denominator;
    }
    if (value<=0||value>1) throw Error(ErrorKind::Input,"Use a common order in (0,1].");
    const auto rounded=value.convert_to<double>();
    if (rounded<=0 || (rounded==1&&value!=1))
        throw Error(ErrorKind::Input,"The exact fractional order is outside the usable binary64 precision. Use mpfdesolve.");
    return rounded;
}

double uniformStep(double lower,double upper,std::size_t steps) {
    if (!steps||steps>maximumSteps||!std::isfinite(lower)||!std::isfinite(upper)||upper<=lower)
        throw Error(ErrorKind::Input,"Use a finite increasing time interval with 1 through 100000 steps.");
    const auto count=static_cast<double>(steps), difference=upper-lower;
    const double h=std::isfinite(difference)?difference/count:upper/count-lower/count;
    if (!std::isfinite(h)||h<=0) throw Error(ErrorKind::Input,"The uniform time step is not representable.");
    return h;
}

double node(double lower,double step,std::size_t index) {
    return std::fma(step,static_cast<double>(index),lower);
}

long double predictorWeight(long double alpha,std::size_t k) {
    if (!k) return 1;
    const long double x=k;
    return std::pow(x,alpha)*std::expm1(alpha*std::log1p(1/x));
}

long double interiorWeight(long double alpha,std::size_t k) {
    if (k==1) return 2*std::expm1(alpha*std::log(2.L));
    const long double x=k, inverse=1/(x*x);
    // Factor the leading binomial term. Remaining even terms are positive
    // for 0<alpha<1, with ratio at most 1/k^2.
    long double term=1,sum=1;
    for (unsigned j=2;j<160;j+=2) {
        term*=(static_cast<long double>(j-1)-alpha)*(static_cast<long double>(j)-alpha)*inverse/((j+1)*(j+2));
        sum+=term;
        if (term<=std::numeric_limits<long double>::epsilon()*sum/4) break;
    }
    return alpha*(1+alpha)*std::pow(x,alpha-1)*sum;
}

long double initialWeight(long double alpha,std::size_t n) {
    if (!n) return alpha;
    const long double x=n+1;
    long double term=1,sum=1;
    for (unsigned j=2;j<160;++j) {
        term*=(static_cast<long double>(j-1)-alpha)/((j+1)*x);
        sum+=term;
        if (term<=std::numeric_limits<long double>::epsilon()*sum/4) break;
    }
    return alpha*(1+alpha)*std::pow(x,alpha-1)*sum/2;
}

Result solve(const Settings& s,const Field& field,std::span<const double> initial,
             std::size_t finalIndex,History prior) {
    const auto n=initial.size();
    if (!field||!n||n>maximumDimension||!finite(initial)||!std::isfinite(s.alpha)||s.alpha<=0||s.alpha>1||
        !std::isfinite(s.lower)||!std::isfinite(s.step)||s.step<=0||!finalIndex||finalIndex>maximumSteps||
        !std::isfinite(s.atol)||s.atol<=0||!std::isfinite(s.rtol)||s.rtol<=0||s.rtol>1||
        !s.maxNonlinear||s.maxNonlinear>500||!s.maxDamping||s.maxDamping>40)
        throw Error(ErrorKind::Input,"Invalid fractional solver dimensions, order, time grid or nonlinear settings.");
    if (finalIndex+1>s.maxHistoryCoordinates/(2*n))
        throw Error(ErrorKind::Resource,"The full fractional history exceeds the storage allowance.");
    const auto previous=prior.rows();
    if ((!prior.initial.empty()||!prior.values.empty()||!prior.rhs.empty()) &&
        (prior.initial.size()!=n||!std::equal(prior.initial.begin(),prior.initial.end(),initial.begin())||
         !previous||previous>finalIndex||prior.values.size()!=previous*n||prior.rhs.size()!=previous*n||
         !finite(prior.values)||!finite(prior.rhs)||
         !std::equal(initial.begin(),initial.end(),prior.values.begin())))
        throw Error(ErrorKind::Input,"The retained fractional history is incomplete or incompatible.");
    if (s.alpha<1) {
        const auto from=previous?previous:std::size_t(1);
        const auto count=finalIndex-from+1;
        if (count*(finalIndex+from)/2>s.maxWork/n/2)
            throw Error(ErrorKind::Resource,"The requested full-memory convolution exceeds the work allowance.");
    }
    double last=s.lower;
    for (std::size_t k=1;k<=finalIndex;++k) {
        if ((k&127u)==1&&s.cancelled&&s.cancelled()) throw Error(ErrorKind::Cancelled,"Fractional integration cancelled.");
        const double time=node(s.lower,s.step,k);
        if (!std::isfinite(time)||time<=last)
            throw Error(ErrorKind::Input,"The uniform fractional grid has collapsed or nonfinite time nodes.");
        last=time;
    }
    Result result;
    result.history=std::move(prior);
    auto& history=result.history;
    history.values.reserve((finalIndex+1)*n);
    history.rhs.reserve((finalIndex+1)*n);
    const Metric metric(s,n);
    Run run{s,field,metric,result,n};
    std::vector<double> x(n),rhs(n),base(n);
    result.status="completed";
    try {
        if (!previous) {
            history.initial.assign(initial.begin(),initial.end());
            run.evaluate(s.lower,initial,rhs);
            history.values.assign(initial.begin(),initial.end());
            history.rhs.assign(rhs.begin(),rhs.end());
        }
        const auto first=previous?previous:std::size_t(1);
        if (s.alpha==1) {
            boost::numeric::odeint::runge_kutta4<std::vector<double>> rk;
            const auto rate=[&](const std::vector<double>& y,std::vector<double>& f,double t) {
                run.evaluate(t,y,f);
            };
            for (std::size_t k=first;k<=finalIndex;++k) {
                std::copy_n(history.values.end()-n,n,x.begin());
                const auto earlier=node(s.lower,s.step,k-1),time=node(s.lower,s.step,k);
                const auto h=time-earlier;
                if (!std::isfinite(h)) throw Error(ErrorKind::Input,"An ordinary limit step exceeds binary64 time range.");
                rk.do_step(rate,x,earlier,h);
                run.evaluate(time,x,rhs);
                history.values.insert(history.values.end(),x.begin(),x.end());
                history.rhs.insert(history.rhs.end(),rhs.begin(),rhs.end());
            }
            return result;
        }

        const long double a=s.alpha,h=s.step;
        const long double predictorScale=std::exp(a*std::log(h)-std::lgamma(1+a));
        const long double correctorScale=predictorScale/(1+a);
        if (!std::isfinite(predictorScale)||correctorScale<=0)
            throw Error(ErrorKind::Arithmetic,"Fractional integration weights are outside representable range.");
        std::vector<long double> predictor(finalIndex),interior(finalIndex+1);
        for (std::size_t k=0;k<finalIndex;++k) {
            run.charge(1);
            predictor[k]=predictorWeight(a,k);
            interior[k+1]=interiorWeight(a,k+1);
        }
        std::vector<Compensated> p(n),c(n);
        for (std::size_t k=first;k<=finalIndex;++k) {
            const auto time=node(s.lower,s.step,k);
            const auto endpoint=initialWeight(a,k-1);
            std::fill(p.begin(),p.end(),Compensated{});
            std::fill(c.begin(),c.end(),Compensated{});
            for (std::size_t j=0;j<k;++j) {
                run.charge(2*n,true);
                const auto wp=predictor[k-j-1],wc=j?interior[k-j]:endpoint;
                for (std::size_t i=0;i<n;++i) {
                    const auto value=history.rhs[j*n+i];
                    p[i].add(wp*value);
                    c[i].add(wc*value);
                }
            }
            for (std::size_t i=0;i<n;++i) {
                x[i]=narrow(initial[i]+predictorScale*p[i].sum);
                base[i]=narrow(initial[i]+correctorScale*c[i].sum);
            }
            if (s.method==Method::Pece) {
                run.evaluate(time,x,rhs);
                for (std::size_t i=0;i<n;++i) x[i]=narrow(base[i]+correctorScale*rhs[i]);
                run.evaluate(time,x,rhs);
            } else if (!run.implicit(time,x,std::span<const double>(history.values).last(n),base,correctorScale,rhs))
                break;
            history.values.insert(history.values.end(),x.begin(),x.end());
            history.rhs.insert(history.rhs.end(),rhs.begin(),rhs.end());
        }
    } catch (const MathDomain&) {
        result.status="rhs_domain";
    }
    return result;
}

Sample sample(const Settings& s,const History& history,std::span<const double> requested,
              std::size_t stride,std::size_t firstIndex) {
    Sample out;
    const auto rows=history.rows(),n=history.initial.size();
    if (!stride) throw Error(ErrorKind::Input,"The output stride must be positive.");
    if (!rows||firstIndex>=rows) return out;
    const auto last=rows-1;
    const auto timeAt=[&](std::size_t k){return node(s.lower,s.step,k);};
    const auto append=[&](double time,std::size_t left,std::size_t right,double weight) {
        out.times.push_back(time);
        for (std::size_t i=0;i<n;++i) {
            out.values.push_back(std::lerp(history.values[left*n+i],history.values[right*n+i],weight));
            out.rhs.push_back(std::lerp(history.rhs[left*n+i],history.rhs[right*n+i],weight));
        }
    };
    if (requested.empty()) {
        for (auto k=firstIndex;k<=last;k+=stride) append(timeAt(k),k,k,0);
        if (out.times.back()!=timeAt(last)) append(timeAt(last),last,last,0);
    } else {
        std::size_t right=firstIndex;
        double previous=-std::numeric_limits<double>::infinity();
        for (const auto time:requested) {
            if (!std::isfinite(time)||time<=previous||time<timeAt(firstIndex)||time>timeAt(last))
                throw Error(ErrorKind::Input,"Use distinct increasing output times within the accepted fractional grid.");
            previous=time;
            while (timeAt(right)<time) ++right;
            if (timeAt(right)==time) append(time,right,right,0);
            else {
                const auto left=right-1;
                append(time,left,right,(time-timeAt(left))/(timeAt(right)-timeAt(left)));
                out.interpolated=true;
            }
        }
    }
    return out;
}

Discrepancy compare(const Settings& settings,const History& coarse,const History& fine,std::size_t stride) {
    const auto n=coarse.initial.size();
    if (!n||!coarse.rows()||stride<2||fine.initial!=coarse.initial||
        (coarse.rows()-1)>(fine.rows()-1)/stride)
        throw Error(ErrorKind::Input,"Refinement comparison requires aligned, complete histories.");
    const Metric metric(settings,n);
    Discrepancy result;
    result.maximumByCoordinate.resize(n);
    std::vector<double> delta(n);
    for (std::size_t j=0;j<coarse.rows();++j) {
        const auto left=std::span<const double>(coarse.values).subspan(j*n,n);
        const auto right=std::span<const double>(fine.values).subspan(stride*j*n,n);
        for (std::size_t k=0;k<n;++k) {
            delta[k]=narrow(static_cast<long double>(right[k])-left[k]);
            result.maximumByCoordinate[k]=std::max(result.maximumByCoordinate[k],std::abs(delta[k]));
        }
        result.maximumScaled=std::max(result.maximumScaled,metric.scaled(settings,delta,left,right));
    }
    return result;
}

} // namespace penta::ode::fractional
