// Included after the standard conforming tetrahedral refinement kernel.
namespace tetra_certified {

using boost::multiprecision::cpp_int;
using Rational=boost::multiprecision::cpp_rational;
using Degree=std::array<unsigned,3>;
using Polynomial=std::map<Degree,Rational>;
using Triple=std::array<Rational,3>;
using tetra_adaptive::Edge;

constexpr unsigned maxFluxDegree=3,maxPhysicalFluxDegree=5,maxStateDegree=4,maxLiftDegree=2;
constexpr uint64_t maxFluxRows=20,maxPhysicalFluxRows=56,maxStateRows=35,maxLiftRows=10,maxForcingRows=35;

Rational dyadic(double value) {
    if(!std::isfinite(value))throw Failure(PENTA_NUMERIC_DOMAIN,"A real value in the tetrahedral certificate is nonfinite.");
    if(value==0)return 0;
    int exponent=0;
    const auto fraction=std::frexp(value,&exponent);
    const auto mantissa=static_cast<int64_t>(std::ldexp(fraction,53));
    exponent-=53;
    if(exponent>=0)return Rational(cpp_int(mantissa)<<exponent);
    return Rational(cpp_int(mantissa))/(cpp_int(1)<<-exponent);
}

void checkBits(const Rational& value) {
    constexpr unsigned maxBits=16384;
    cpp_int magnitude=numerator(value);
    if(magnitude<0)magnitude=-magnitude;
    if((magnitude!=0&&boost::multiprecision::msb(magnitude)>=maxBits)||
       boost::multiprecision::msb(denominator(value))>=maxBits)
        throw Failure(PENTA_NUMERIC_RESOURCE,"The exact tetrahedral certificate exceeded its coefficient budget.");
}

void accumulate(Polynomial& result,const Degree& degree,const Rational& contribution) {
    if(contribution==0)return;
    const auto [entry,added]=result.try_emplace(degree,contribution);
    if(!added)entry->second+=contribution;
    if(entry->second==0)result.erase(entry);
    else checkBits(entry->second);
}

void add(Polynomial& result,const Polynomial& input,const Rational& scale,VolumeWork& work) {
    work.check(input.size());
    for(const auto& [degree,value]:input)accumulate(result,degree,scale*value);
}

Polynomial product(const Polynomial& a,const Polynomial& b,VolumeWork& work) {
    work.check(a.size()*b.size());
    Polynomial result;
    for(const auto& [p,u]:a)for(const auto& [q,v]:b)
        accumulate(result,{p[0]+q[0],p[1]+q[1],p[2]+q[2]},u*v);
    return result;
}

Polynomial derivative(const Polynomial& source,unsigned direction,VolumeWork& work) {
    work.check(source.size());
    Polynomial result;
    for(const auto& [degree,value]:source)if(degree[direction]) {
        auto reduced=degree;
        --reduced[direction];
        result.emplace(reduced,value*degree[direction]);
    }
    return result;
}

Triple cross(const Triple& a,const Triple& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}

Rational dot(const Triple& a,const Triple& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

struct CellMap {
    std::array<Polynomial,3> coordinate;
    std::array<Triple,3> inverse;
    Rational determinant;
};

CellMap affineMap(const mfem::Mesh& mesh,const mfem::Array<int>& vertices) {
    const auto* origin=mesh.GetVertex(vertices[0]);
    std::array<Triple,3> columns;
    CellMap map;
    for(unsigned physical=0;physical<3;++physical) {
        const auto offset=dyadic(origin[physical]);
        accumulate(map.coordinate[physical],{},offset);
        for(unsigned reference=0;reference<3;++reference) {
            columns[reference][physical]=dyadic(mesh.GetVertex(vertices[reference+1])[physical])-offset;
            Degree degree{};
            degree[reference]=1;
            accumulate(map.coordinate[physical],degree,columns[reference][physical]);
        }
    }
    map.inverse={cross(columns[1],columns[2]),cross(columns[2],columns[0]),cross(columns[0],columns[1])};
    const auto determinant=dot(columns[0],map.inverse[0]);
    if(determinant==0)throw Failure(PENTA_NUMERIC_DOMAIN,"The exact tetrahedral affine map is singular.");
    for(auto& row:map.inverse)for(auto& factor:row)factor/=determinant;
    map.determinant=determinant<0?-determinant:determinant;
    return map;
}

Degree readDegree(const double* row,unsigned limit) {
    Degree degree{};
    for(unsigned axis=0;axis<3;++axis) {
        if(!std::isfinite(row[axis])||row[axis]<0||row[axis]>limit||std::floor(row[axis])!=row[axis])
            throw Failure(PENTA_NUMERIC_ARGUMENT,"Certified polynomial monomials need bounded nonnegative integer exponents.");
        degree[axis]=static_cast<unsigned>(row[axis]);
    }
    if(degree[0]+degree[1]+degree[2]>limit)
        throw Failure(PENTA_NUMERIC_ARGUMENT,"A certified polynomial monomial exceeds its total degree limit.");
    return degree;
}

constexpr std::array<std::array<unsigned,3>,3> symmetricIndex{{{0,3,4},{3,1,5},{4,5,2}}};

template<class Scalar> bool positiveDefinite(const std::array<Scalar,6>& entries) {
    const auto& [xx,yy,zz,xy,xz,yz]=entries;
    return xx>0&&xx*yy-xy*xy>0&&
        xx*(yy*zz-yz*yz)-xy*(xy*zz-yz*xz)+xz*(xy*yz-yy*xz)>0;
}

constexpr std::array<Degree,10> tensorMonomials{
    Degree{},Degree{1,0,0},Degree{0,1,0},Degree{0,0,1},Degree{2,0,0},
    Degree{0,2,0},Degree{0,0,2},Degree{1,1,0},Degree{1,0,1},Degree{0,1,1}};
constexpr std::array<std::array<unsigned,2>,6> tensorEdges{
    std::array<unsigned,2>{0,1},{0,2},{0,3},{1,2},{1,3},{2,3}};

class PolynomialDiffusion final:public mfem::MatrixCoefficient {
public:
    using Tensor=std::array<Rational,6>;
    struct BernsteinControls {
        std::array<Tensor,4> vertices;
        std::array<Tensor,6> edges;
    };

    PolynomialDiffusion(const double* source,bool quadratic,VolumeWork& work)
        :mfem::MatrixCoefficient(3,true),work_(work),quadratic_(quadratic) {
        for(unsigned row=0;row<rowCount();++row) {
            for(unsigned column=0;column<6;++column) {
                const auto value=source[6*row+column];
                if(!std::isfinite(value))
                    throw Failure(PENTA_NUMERIC_ARGUMENT,"Diffusion tensor coefficients must be finite binary64 values.");
                rounded_[row][column]=value;
                accumulate(physical_[column],tensorMonomials[row],dyadic(value));
            }
        }
    }

    bool quadratic() const {return quadratic_;}
    unsigned degree() const {return quadratic_?2:1;}

    void requirePositive(const penta_fem_tetra_request_v1& mesh) const {
        if(!mesh.vertices)throw Failure(PENTA_NUMERIC_ARGUMENT,"Tensor diffusion requires tetrahedral vertices.");
        if(!quadratic_) {
            for(uint64_t vertex=0;vertex<mesh.vertex_count;++vertex) {
                work_.check(30);
                if(!positiveDefinite(matrixAt(exactPoint(mesh.vertices+3*vertex))))
                    throw Failure(PENTA_NUMERIC_ARGUMENT,"The exact affine diffusion tensor must be positive definite at every mesh vertex.");
            }
            return;
        }
        if(!mesh.tetrahedra)throw Failure(PENTA_NUMERIC_ARGUMENT,"Quadratic diffusion requires tetrahedral connectivity.");
        for(uint64_t cell=0;cell<mesh.element_count;++cell) {
            std::array<const double*,4> points{};
            for(unsigned corner=0;corner<4;++corner) {
                const auto id=mesh.tetrahedra[4*cell+corner];
                if(!id||id>mesh.vertex_count)
                    throw Failure(PENTA_NUMERIC_ARGUMENT,"Invalid tetrahedral vertex index in the diffusion certificate.");
                points[corner]=mesh.vertices+3*(id-1);
            }
            const auto controls=bernstein(points);
            if(!std::all_of(controls.vertices.begin(),controls.vertices.end(),
                            [](const auto& value){return positiveDefinite(value);})||
               !std::all_of(controls.edges.begin(),controls.edges.end(),
                            [](const auto& value){return positiveDefinite(value);}))
                throw Failure(PENTA_NUMERIC_ARGUMENT,
                    "Every exact quadratic diffusion Bernstein control tensor must be positive definite on every tetrahedron.");
        }
    }

    BernsteinControls bernstein(const std::array<const double*,4>& vertices) const {
        BernsteinControls controls;
        std::array<Triple,4> points;
        for(unsigned corner=0;corner<4;++corner) {
            points[corner]=exactPoint(vertices[corner]);
            controls.vertices[corner]=matrixAt(points[corner]);
        }
        if(quadratic_)for(unsigned edge=0;edge<tensorEdges.size();++edge) {
            const auto [i,j]=tensorEdges[edge];
            Triple midpoint;
            for(unsigned axis=0;axis<3;++axis)midpoint[axis]=(points[i][axis]+points[j][axis])/2;
            auto& control=controls.edges[edge];
            control=matrixAt(midpoint);
            for(unsigned entry=0;entry<control.size();++entry) {
                control[entry]=2*control[entry]-(controls.vertices[i][entry]+controls.vertices[j][entry])/2;
                checkBits(control[entry]);
            }
        }
        return controls;
    }

    Tensor inverse(const Tensor& entries) const {
        work_.check(48);
        const auto& [xx,yy,zz,xy,xz,yz]=entries;
        Tensor result{yy*zz-yz*yz,xx*zz-xz*xz,xx*yy-xy*xy,
                      xz*yz-xy*zz,xy*yz-xz*yy,xy*xz-xx*yz};
        const Rational determinant=xx*result[0]+xy*result[3]+xz*result[4];
        if(!positiveDefinite(entries)||determinant<=0)
            throw Failure(PENTA_NUMERIC_DOMAIN,"The certified inverse envelope needs positive definite control tensors.");
        for(auto& coefficient:result) {
            coefficient/=determinant;
            checkBits(coefficient);
        }
        return result;
    }

    const std::array<Polynomial,6>& entries() const {return physical_;}

    std::array<Polynomial,3> apply(const std::array<Polynomial,3>& gradient,VolumeWork& work) const {
        std::array<Polynomial,3> flux;
        for(unsigned row=0;row<3;++row)for(unsigned column=0;column<3;++column)
            add(flux[row],product(physical_[symmetricIndex[row][column]],gradient[column],work),1,work);
        return flux;
    }

    void Eval(mfem::DenseMatrix& result,mfem::ElementTransformation& transform,
              const mfem::IntegrationPoint& point) override {
        work_.check(6*rowCount());
        mfem::Vector position(3);
        transform.Transform(point,position);
        const long double x=position[0],y=position[1],z=position[2];
        std::array<long double,10> monomials{1,x,y,z};
        if(quadratic_) {
            monomials[4]=x*x;
            monomials[5]=y*y;
            monomials[6]=z*z;
            monomials[7]=x*y;
            monomials[8]=x*z;
            monomials[9]=y*z;
        }
        std::array<double,6> entries{};
        double scale=0;
        for(unsigned column=0;column<6;++column) {
            long double value=rounded_[0][column];
            for(unsigned row=1;row<rowCount();++row)
                if(rounded_[row][column]!=0)
                    value=std::fma(static_cast<long double>(rounded_[row][column]),monomials[row],value);
            entries[column]=static_cast<double>(value);
            if(!std::isfinite(entries[column]))
                throw Failure(PENTA_NUMERIC_DOMAIN,"The diffusion tensor exceeds the numerical assembly range.");
            scale=std::max(scale,std::abs(entries[column]));
        }
        std::array<long double,6> normalized{};
        if(scale>0)for(unsigned i=0;i<normalized.size();++i)
            normalized[i]=static_cast<long double>(entries[i])/scale;
        if(!positiveDefinite(normalized))
            throw Failure(PENTA_NUMERIC_DOMAIN,"Numerical assembly cannot resolve the positive definite diffusion tensor.");
        result.SetSize(3,3);
        for(unsigned row=0;row<3;++row)for(unsigned column=0;column<3;++column)
            result(row,column)=entries[symmetricIndex[row][column]];
    }
private:
    unsigned rowCount() const {return quadratic_?10:4;}

    static Triple exactPoint(const double* vertex) {
        return {dyadic(vertex[0]),dyadic(vertex[1]),dyadic(vertex[2])};
    }

    Tensor matrixAt(const Triple& position) const {
        work_.check(6*rowCount());
        Tensor result{};
        for(unsigned column=0;column<result.size();++column)
            for(const auto& [degree,coefficient]:physical_[column]) {
                Rational term=coefficient;
                for(unsigned axis=0;axis<3;++axis)
                    for(unsigned exponent=0;exponent<degree[axis];++exponent)term*=position[axis];
                result[column]+=term;
                checkBits(result[column]);
            }
        return result;
    }

    std::array<Polynomial,6> physical_{};
    std::array<std::array<double,6>,10> rounded_{};
    VolumeWork& work_;
    bool quadratic_;
};

class AffineReaction final : public mfem::Coefficient {
public:
    AffineReaction(const double* values,VolumeWork& work) : work_(work) {
        for(unsigned i=0;i<4;++i) {
            exact_[i]=dyadic(values[i]);
            rounded_[i]=values[i];
            Degree degree{};
            if(i)degree[i-1]=1;
            accumulate(polynomial_,degree,exact_[i]);
        }
    }

    Rational at(const double* point) const {
        work_.check(4);
        auto value=exact_[0];
        for(unsigned axis=0;axis<3;++axis)value+=exact_[axis+1]*dyadic(point[axis]);
        checkBits(value);
        if(value<=0)throw Failure(PENTA_NUMERIC_ARGUMENT,"Affine reaction must be exactly positive at every mesh vertex.");
        return value;
    }

    const Polynomial& polynomial() const { return polynomial_; }

    mfem::real_t Eval(mfem::ElementTransformation& element,const mfem::IntegrationPoint& ip) override {
        work_.check(4);
        mfem::Vector point(3);
        element.Transform(ip,point);
        double value=rounded_[0];
        for(unsigned axis=0;axis<3;++axis)value=std::fma(rounded_[axis+1],point[axis],value);
        if(!(value>0)||!std::isfinite(value))
            throw Failure(PENTA_NUMERIC_DOMAIN,"The positive affine reaction cannot be evaluated reliably in binary64.");
        return value;
    }

private:
    VolumeWork& work_;
    std::array<Rational,4> exact_{};
    std::array<double,4> rounded_{};
    Polynomial polynomial_;
};

struct Equilibrium {
    std::array<Polynomial,3> components,physicalFlux;
    Polynomial state,lift,reactionResidual,forcingExact;
    std::vector<std::pair<Degree,double>> forcing;
    uint64_t term_count=0;
    Rational diffusion,reaction;
    bool directFlux;

    Equilibrium(const penta_fem_tetra_certified_request_v1& request,uint64_t liftRows,VolumeWork& work,
                const PolynomialDiffusion* affine,bool physicalFluxInput,uint64_t forcingRows,
                const AffineReaction* screened)
        :diffusion(dyadic(request.refinement.tetra.base.diffusion)),
         reaction(dyadic(request.refinement.tetra.base.reaction)),directFlux(physicalFluxInput) {
        Polynomial load;
        auto& witness=directFlux?physicalFlux:components;
        for(uint64_t i=0;i<request.flux_rows;++i) {
            work.check(5);
            const auto* row=request.flux+6*i;
            const auto degree=readDegree(row,directFlux?maxPhysicalFluxDegree:maxFluxDegree);
            for(unsigned axis=0;axis<3;++axis) {
                if(!std::isfinite(row[axis+3]))
                    throw Failure(PENTA_NUMERIC_ARGUMENT,"Flux coefficients must be finite binary64 values.");
                accumulate(witness[axis],degree,dyadic(row[axis+3]));
            }
        }
        if(affine&&!directFlux)physicalFlux=affine->apply(components,work);
        if(affine||directFlux) {
            for(unsigned axis=0;axis<3;++axis)
                add(load,derivative(physicalFlux[axis],axis,work),-1,work);
        } else for(unsigned axis=0;axis<3;++axis)
            add(load,derivative(components[axis],axis,work),-diffusion,work);
        if(reaction>0) {
            for(uint64_t i=0;i<request.state_rows;++i) {
                work.check(5);
                const auto* row=request.state+4*i;
                if(!std::isfinite(row[3]))
                    throw Failure(PENTA_NUMERIC_ARGUMENT,"Equilibrated state coefficients must be finite binary64 values.");
                accumulate(state,readDegree(row,maxStateDegree),dyadic(row[3]));
            }
            add(load,state,reaction,work);
        }
        if(forcingRows) {
            Polynomial supplied;
            for(uint64_t i=0;i<forcingRows;++i) {
                work.check(5);
                const auto* row=request.forcing_polynomial+4*i;
                if(!std::isfinite(row[3]))
                    throw Failure(PENTA_NUMERIC_ARGUMENT,"Supplied load coefficients must be finite binary64 values.");
                accumulate(supplied,readDegree(row,maxStateDegree),dyadic(row[3]));
            }
            if(screened) {
                forcingExact=supplied;
                reactionResidual=supplied;
                add(reactionResidual,load,-1,work); // f + div(J), before the Dirichlet lift.
                load=std::move(supplied);
            } else if(supplied!=load)
                throw Failure(PENTA_NUMERIC_ARGUMENT,"The supplied polynomial load does not equal the exact equilibrated load.");
        }
        for(uint64_t i=0;i<liftRows;++i) {
            work.check(5);
            const auto* row=request.lift+4*i;
            if(!std::isfinite(row[3]))
                throw Failure(PENTA_NUMERIC_ARGUMENT,"Dirichlet lift coefficients must be finite binary64 values.");
            accumulate(lift,readDegree(row,maxLiftDegree),dyadic(row[3]));
        }
        // Assemble the load of the homogeneous correction to u = g + w.
        if(liftRows) {
            if(affine) {
                std::array<Polynomial,3> gradient;
                for(unsigned axis=0;axis<3;++axis)gradient[axis]=derivative(lift,axis,work);
                const auto flux=affine->apply(gradient,work);
                for(unsigned axis=0;axis<3;++axis)add(load,derivative(flux[axis],axis,work),1,work);
            } else for(unsigned axis=0;axis<3;++axis)
                add(load,derivative(derivative(lift,axis,work),axis,work),diffusion,work);
            if(screened)add(load,product(screened->polynomial(),lift,work),-1,work);
            else add(load,lift,-reaction,work);
        }
        for(const auto& [degree,value]:load) {
            const auto rounded=value.convert_to<double>();
            if(!std::isfinite(rounded))
                throw Failure(PENTA_NUMERIC_DOMAIN,"The polynomial load exceeds the numerical solve's range.");
            forcing.emplace_back(degree,rounded);
            term_count+=(degree[0]+degree[1]+degree[2])+2;
        }
    }

    static int evaluate(void* raw,double x,double y,double z,double* out,char*,uint64_t) noexcept {
        const auto& self=*static_cast<Equilibrium*>(raw);
        const std::array<double,3> position{x,y,z};
        *out=0;
        for(const auto& [degree,coefficient]:self.forcing) {
            auto term=coefficient;
            for(unsigned axis=0;axis<3;++axis)for(unsigned p=0;p<degree[axis];++p)
                term*=position[axis];
            *out+=term;
        }
        return 0;
    }
};

struct Nodes {
    using Weights=std::array<unsigned,4>;
    using NodeKey=std::array<int,3>;
    std::array<Polynomial,4> lambda;
    std::map<NodeKey,int> numbering;
    std::map<int,NodeKey> reverse;
    std::map<Weights,Polynomial> shapes;
    unsigned order;

    explicit Nodes(unsigned requestedOrder) : order(requestedOrder) {
        if(order<2||order>3)throw Failure(PENTA_NUMERIC_VERSION,"Unsupported exact tetrahedral node order.");
        lambda[0].emplace(Degree{},1);
        for(unsigned i=0;i<3;++i) {
            Degree degree{};
            degree[i]=1;
            lambda[i+1].emplace(degree,1);
            lambda[0].emplace(degree,-1);
        }
    }

    NodeKey key(const mfem::Array<int>& vertices,const Weights& weights) const {
        NodeKey result{-1,-1,-1};
        unsigned slot=0;
        for(int i=0;i<vertices.Size();++i)
            for(unsigned n=0;n<weights[static_cast<unsigned>(i)];++n) {
                if(slot>=order)
                    throw Failure(PENTA_NUMERIC_VERSION,"Too many components in the exact tetrahedral node key.");
                result[slot++]=vertices[i];
            }
        if(slot!=order)throw Failure(PENTA_NUMERIC_VERSION,"Incomplete exact tetrahedral node key.");
        if(order==2) {
            if(result[0]>result[1])std::swap(result[0],result[1]);
        } else std::sort(result.begin(),result.end());
        return result;
    }

    const Polynomial& shape(const Weights& weights,VolumeWork& work) {
        const auto present=shapes.find(weights);
        if(present!=shapes.end())return present->second;
        Polynomial result{{Degree{},1}};
        for(unsigned axis=0;axis<4;++axis)
            for(unsigned n=0;n<weights[axis];++n) {
                Polynomial factor;
                const Rational denominator=n+1;
                add(factor,lambda[axis],Rational(order)/denominator,work);
                accumulate(factor,{},-Rational(n)/denominator);
                result=product(result,factor,work);
            }
        return shapes.emplace(weights,std::move(result)).first->second;
    }

    Polynomial field(const mfem::GridFunction& state,int element,const mfem::Array<int>& vertices,
                     VolumeWork& work) {
        const auto* space=state.FESpace();
        const auto* fe=space->GetFE(element);
        const auto& points=fe->GetNodes();
        const int count=order==2?10:20;
        mfem::Array<int> dofs;
        space->GetElementDofs(element,dofs);
        if(fe->GetOrder()!=static_cast<int>(order)||dofs.Size()!=count||points.GetNPoints()!=count)
            throw Failure(PENTA_NUMERIC_VERSION,"The native tetrahedron is incompatible with the exact nodal certificate.");
        Polynomial result;
        std::set<NodeKey> local;
        for(int i=0;i<count;++i) {
            work.check();
            const auto& point=points.IntPoint(i);
            const std::array<double,4> barycentric{1-point.x-point.y-point.z,point.x,point.y,point.z};
            Weights weights{};
            for(unsigned axis=0;axis<4;++axis) {
                const auto scaled=barycentric[axis]*order;
                const auto integer=std::round(scaled);
                if(!(integer>=0&&integer<=order)||
                   std::abs(scaled-integer)>32*std::numeric_limits<double>::epsilon())
                    throw Failure(PENTA_NUMERIC_VERSION,"Native tetrahedral nodal layout does not match the exact equispaced lattice.");
                weights[axis]=static_cast<unsigned>(integer);
            }
            const auto node=key(vertices,weights);
            if(dofs[i]<0||dofs[i]>=state.Size()||!local.insert(node).second)
                throw Failure(PENTA_NUMERIC_VERSION,"Invalid or duplicate exact tetrahedral node DOF.");
            const auto index=numbering.try_emplace(node,dofs[i]).first->second;
            const auto location=reverse.try_emplace(dofs[i],node).first->second;
            if(index!=dofs[i]||location!=node)
                throw Failure(PENTA_NUMERIC_VERSION,"The tetrahedral space does not share exact face trace degrees.");
            const auto value=dyadic(state[dofs[i]]);
            if(value!=0)add(result,shape(weights,work),value,work);
        }
        return result;
    }

    void writeLiftedValues(const mfem::Mesh& mesh,const mfem::GridFunction& state,
                           const Polynomial& lift,VolumeWork& work,std::vector<double>& values) const {
        if(numbering.size()!=static_cast<std::size_t>(state.Size()))
            throw Failure(PENTA_NUMERIC_VERSION,"The native tetrahedral space has unmatched lift nodes.");
        values.resize(static_cast<std::size_t>(state.Size()));
        for(const auto& [node,index]:numbering) {
            Triple coordinate{};
            for(unsigned corner=0;corner<order;++corner) {
                work.check(3);
                const auto* point=mesh.GetVertex(node[corner]);
                for(unsigned axis=0;axis<3;++axis)coordinate[axis]+=dyadic(point[axis])/order;
            }
            auto value=dyadic(state[index]);
            for(const auto& [degree,coefficient]:lift) {
                work.check(3+degree[0]+degree[1]+degree[2]);
                Rational term=coefficient;
                for(unsigned axis=0;axis<3;++axis)
                    for(unsigned power=0;power<degree[axis];++power)term*=coordinate[axis];
                value+=term;
                checkBits(value);
            }
            const auto rounded=value.convert_to<double>();
            if(!std::isfinite(rounded))
                throw Failure(PENTA_NUMERIC_DOMAIN,"The lifted display value exceeds the binary64 output range.");
            values[static_cast<std::size_t>(index)]=rounded;
        }
    }

    void requireTrace(mfem::Mesh& mesh,const mfem::GridFunction& state,double trace,
                      const std::vector<int>& essential,VolumeWork& work) const {
        mfem::Array<int> face;
        for(int boundary=0;boundary<mesh.GetNBE();++boundary) {
            work.check();
            if(!essential.at(static_cast<std::size_t>(mesh.GetBdrAttribute(boundary)-1)))continue;
            mesh.GetBdrElementVertices(boundary,face);
            if(face.Size()!=3)throw Failure(PENTA_NUMERIC_VERSION,"The certificate needs triangular boundary traces.");
            for(unsigned a=0;a<=order;++a)for(unsigned b=0;b<=order-a;++b) {
                work.check();
                const auto node=numbering.find(key(face,{a,b,order-a-b,0}));
                if(node==numbering.end()||state[node->second]!=trace)
                    throw Failure(PENTA_NUMERIC_DOMAIN,"The field does not have the exact prescribed Dirichlet trace.");
            }
        }
    }
};

double upwardRoot(const Rational& square) {
    if(square<0)throw Failure(PENTA_NUMERIC_INTERNAL,"The exact squared flux norm is negative.");
    if(square==0)return 0;
    const auto exponent=static_cast<int>(boost::multiprecision::msb(numerator(square)))-
                        static_cast<int>(boost::multiprecision::msb(denominator(square)));
    auto half=exponent/2;
    if(half < -1075)return std::numeric_limits<double>::denorm_min();
    if(half > 1024)throw Failure(PENTA_NUMERIC_DOMAIN,"The certified bound exceeds the binary64 output range.");
    Rational scaled=square;
    if(half<0)scaled*=cpp_int(1)<<(-2*half);
    else scaled/=cpp_int(1)<<(2*half);
    auto estimate=std::ldexp(std::sqrt(scaled.convert_to<double>()),half);
    const auto maximum=std::numeric_limits<double>::max();
    if(!std::isfinite(estimate))estimate=maximum;
    for(unsigned i=0;i<8;++i) {
        const auto rounded=dyadic(estimate);
        if(rounded*rounded>=square)return estimate;
        if(estimate==maximum)break;
        estimate=std::nextafter(estimate,maximum);
    }
    throw Failure(PENTA_NUMERIC_DOMAIN,"Cannot round the certified bound upward to a finite binary64 value.");
}

using CoordinatePowers=std::array<std::array<Polynomial,maxPhysicalFluxDegree+1>,3>;

Polynomial pullback(const Polynomial& source,const CoordinatePowers& powers,VolumeWork& work) {
    Polynomial result;
    for(const auto& [degree,value]:source)
        add(result,product(product(powers[0][degree[0]],powers[1][degree[1]],work),
                           powers[2][degree[2]],work),value,work);
    return result;
}

#include "fem_tetra_certified_rt0.inc"

struct RobinFace {
    std::array<int,3> meshVertices;
    std::array<int,3> cellVertices;
    unsigned normalAxis;
    int normalSign;
    double coefficient;
    double load;
};
using RobinFaces=std::vector<std::vector<RobinFace>>;

// The face transform and outward orientation come from exact dyadic
// vertices. Ordinary Neumann data are tested without rounding a square root.
RobinFaces inspectNaturalFlux(VolumeWork& work,mfem::Mesh& mesh,const Equilibrium& equilibrium,
                             const std::vector<int>& essential,const std::vector<double>& fluxValues,unsigned tensorDegree) {
    RobinFaces robin(work.robinGroups.empty()?0:static_cast<std::size_t>(mesh.GetNE()));
    const bool physical=tensorDegree>0||equilibrium.directFlux;
    const unsigned faceDegreeLimit=equilibrium.directFlux?maxPhysicalFluxDegree:maxFluxDegree+tensorDegree;
    mfem::Array<int> face,cell;
    for(int boundary=0;boundary<mesh.GetNBE();++boundary) {
        work.check();
        const auto attribute=static_cast<std::size_t>(mesh.GetBdrAttribute(boundary)-1);
        if(essential.at(attribute))continue;
        mesh.GetBdrElementVertices(boundary,face);
        int adjacent=-1,orientation=0;
        mesh.GetBdrElementAdjacentElement(boundary,adjacent,orientation);
        if(face.Size()!=3||adjacent<0||adjacent>=mesh.GetNE())
            throw Failure(PENTA_NUMERIC_VERSION,"The certified natural flux requires triangular exterior faces.");
        mesh.GetElementVertices(adjacent,cell);
        int opposite=-1;
        for(int i=0;i<cell.Size();++i)if(cell[i]!=face[0]&&cell[i]!=face[1]&&cell[i]!=face[2]) {
            if(opposite!=-1)throw Failure(PENTA_NUMERIC_INTERNAL,"The tetrahedral face does not match its incident cell.");
            opposite=cell[i];
        }
        if(cell.Size()!=4||opposite<0)
            throw Failure(PENTA_NUMERIC_INTERNAL,"The tetrahedral face has no incident vertex for orientation.");

        Triple origin,a,b,interior;
        for(unsigned axis=0;axis<3;++axis) {
            origin[axis]=dyadic(mesh.GetVertex(face[0])[axis]);
            a[axis]=dyadic(mesh.GetVertex(face[1])[axis])-origin[axis];
            b[axis]=dyadic(mesh.GetVertex(face[2])[axis])-origin[axis];
            interior[axis]=dyadic(mesh.GetVertex(opposite)[axis])-origin[axis];
        }
        auto normal=cross(a,b);
        const auto side=dot(normal,interior);
        if(side==0)throw Failure(PENTA_NUMERIC_DOMAIN,"The exact normal is degenerate on a tetrahedral boundary face.");
        if(side>0)for(auto& value:normal)value=-value;
        if(!robin.empty()&&work.robinByAttribute.at(attribute)>0) {
            unsigned axis=0,directions=0;
            for(unsigned i=0;i<3;++i)if(normal[i]!=0) {
                axis=i;
                ++directions;
            }
            if(directions!=1)
                throw Failure(PENTA_NUMERIC_ARGUMENT,"Certified Robin faces must be exactly axis-aligned.");
            RobinFace trace{{},{},axis,normal[axis]>0?1:-1,work.robinByAttribute[attribute],fluxValues.at(attribute)};
            for(unsigned i=0;i<3;++i) {
                const auto where=std::find(cell.begin(),cell.end(),face[i]);
                if(where==cell.end())
                    throw Failure(PENTA_NUMERIC_INTERNAL,"Robin face is missing a reference tetrahedral vertex.");
                trace.meshVertices[i]=face[i];
                trace.cellVertices[i]=static_cast<int>(where-cell.begin());
            }
            robin[static_cast<std::size_t>(adjacent)].push_back(trace);
            continue;
        }
        CoordinatePowers powers;
        for(unsigned axis=0;axis<3;++axis) {
            Polynomial coordinate;
            accumulate(coordinate,{},origin[axis]);
            accumulate(coordinate,{1,0,0},a[axis]);
            accumulate(coordinate,{0,1,0},b[axis]);
            powers[axis][0].emplace(Degree{},1);
            for(unsigned i=1;i<=faceDegreeLimit;++i)
                powers[axis][i]=product(powers[axis][i-1],coordinate,work);
        }
        Polynomial normalFlux;
        const auto& flux=physical?equilibrium.physicalFlux:equilibrium.components;
        const Rational scale=physical?Rational(1):equilibrium.diffusion;
        for(unsigned axis=0;axis<3;++axis)
            if(normal[axis]!=0)
                add(normalFlux,pullback(flux[axis],powers,work),scale*normal[axis],work);
        const auto expected=dyadic(fluxValues.at(attribute));
        Rational observed=0;
        if(normalFlux.size()==1&&normalFlux.begin()->first==Degree{})observed=normalFlux.begin()->second;
        else if(!normalFlux.empty())
            throw Failure(PENTA_NUMERIC_ARGUMENT,"The polynomial flux witness varies along a face with constant Neumann data.");
        if(observed*expected<0||observed*observed!=expected*expected*dot(normal,normal))
            throw Failure(PENTA_NUMERIC_ARGUMENT,"The polynomial flux witness does not equal the exact prescribed outward Neumann flux.");
    }
    return robin;
}

Rational robinSquaredError(const RobinFace& trace,mfem::Mesh& mesh,const Polynomial& field,
                           const Equilibrium& equilibrium,VolumeWork& work) {
    CoordinatePowers powers;
    auto setAxis=[&](unsigned axis,const Rational& origin,const Rational& a,const Rational& b) {
        Polynomial coordinate;
        accumulate(coordinate,Degree{},origin);
        accumulate(coordinate,Degree{1,0,0},a);
        accumulate(coordinate,Degree{0,1,0},b);
        powers[axis][0].emplace(Degree{},1);
        for(unsigned j=1;j<=maxPhysicalFluxDegree;++j)
            powers[axis][j]=product(powers[axis][j-1],coordinate,work);
    };
    Triple a,b;
    for(unsigned axis=0;axis<3;++axis) {
        const auto origin=dyadic(mesh.GetVertex(trace.meshVertices[0])[axis]);
        a[axis]=dyadic(mesh.GetVertex(trace.meshVertices[1])[axis])-origin;
        b[axis]=dyadic(mesh.GetVertex(trace.meshVertices[2])[axis])-origin;
        setAxis(axis,origin,a[axis],b[axis]);
    }
    Polynomial residual;
    accumulate(residual,Degree{},dyadic(trace.load));
    add(residual,pullback(equilibrium.physicalFlux[trace.normalAxis],powers,work),-trace.normalSign,work);

    const auto coefficient=dyadic(trace.coefficient);
    for(unsigned axis=0;axis<3;++axis) {
        const int localVertex=static_cast<int>(axis)+1;
        const int origin=trace.cellVertices[0]==localVertex;
        setAxis(axis,origin,static_cast<int>(trace.cellVertices[1]==localVertex)-origin,
                static_cast<int>(trace.cellVertices[2]==localVertex)-origin);
    }
    add(residual,pullback(field,powers,work),-coefficient,work);
    const auto squared=product(residual,residual,work);
    static constexpr std::array<uint64_t,13> factorial{
        1,1,2,6,24,120,720,5040,40320,362880,3628800,39916800,479001600};
    Rational reference=0;
    for(const auto& [degrees,value]:squared) {
        work.check();
        if(degrees[2]!=0)throw Failure(PENTA_NUMERIC_INTERNAL,"Robin residual is not a face polynomial.");
        reference+=value*factorial.at(degrees[0])*factorial.at(degrees[1])/
            factorial.at(degrees[0]+degrees[1]+2);
        checkBits(reference);
    }
    if(reference<0)throw Failure(PENTA_NUMERIC_INTERNAL,"The exact Robin squared residual is negative.");
    const Rational measure=abs(cross(a,b)[trace.normalAxis]);
    return measure*reference/coefficient;
}

Rational referenceIntegral(const Polynomial& integrand,VolumeWork& work) {
    static constexpr std::array<uint64_t,16> factorial{
        1,1,2,6,24,120,720,5040,40320,362880,3628800,39916800,479001600,6227020800,
        87178291200,1307674368000};
    Rational integrated=0;
    for(const auto& [degree,value]:integrand) {
        work.check();
        integrated+=value*factorial.at(degree[0])*factorial.at(degree[1])*factorial.at(degree[2])/
            factorial.at(degree[0]+degree[1]+degree[2]+3);
        checkBits(integrated);
    }
    return integrated;
}

Rational referenceSquareIntegral(const Polynomial& defect,VolumeWork& work) {
    const auto integrated=referenceIntegral(product(defect,defect,work),work);
    if(integrated<0)throw Failure(PENTA_NUMERIC_INTERNAL,"The exact cell squared norm is negative.");
    return integrated;
}

Rational weightedEnergy(const std::array<Polynomial,3>& defect,const std::array<Polynomial,6>& weight,
                        VolumeWork& work) {
    Polynomial quadratic;
    for(unsigned i=0;i<3;++i)for(unsigned j=i;j<3;++j) {
        const auto& entry=weight[symmetricIndex[i][j]];
        if(!entry.empty())add(quadratic,product(entry,product(defect[i],defect[j],work),work),i==j?1:2,work);
    }
    const auto energy=referenceIntegral(quadratic,work);
    if(energy<0)throw Failure(PENTA_NUMERIC_INTERNAL,"The exact matrix-weighted energy is negative.");
    return energy;
}

std::vector<double> inspectField(VolumeWork& work,mfem::Mesh& mesh,const mfem::GridFunction& state,
                                 const Equilibrium& equilibrium,double trace,const std::vector<int>& essential,
                                 std::vector<double>* liftedValues,const PolynomialDiffusion* affine,
                                 const AffineReaction* screened,double* rt0Preview,const RobinFaces& robin) {
    const bool certify=work.report.converged;
    std::vector<double> bounds(certify?static_cast<std::size_t>(mesh.GetNE()):0);
    mfem::Array<int> vertices;
    Nodes nodes(work.request.order);
    for(int cell=0;cell<mesh.GetNE();++cell) {
        work.check(50);
        mesh.GetElementVertices(cell,vertices);
        if(vertices.Size()!=4)throw Failure(PENTA_NUMERIC_INTERNAL,"The rigorous estimator received a non-tetrahedral cell.");
        auto field=nodes.field(state,cell,vertices,work);
        if(!certify)continue;
        const auto map=affineMap(mesh,vertices);
        std::array<Polynomial,3> derivatives;
        CoordinatePowers powers;
        const unsigned degreeLimit=equilibrium.directFlux?maxPhysicalFluxDegree:
            (screened||equilibrium.reaction>0)?maxStateDegree:maxFluxDegree;
        for(unsigned axis=0;axis<3;++axis) {
            powers[axis][0].emplace(Degree{},1);
            for(unsigned i=1;i<=degreeLimit;++i)
                powers[axis][i]=product(powers[axis][i-1],map.coordinate[axis],work);
        }
        if(liftedValues)add(field,pullback(equilibrium.lift,powers,work),1,work);
        for(unsigned axis=0;axis<3;++axis)derivatives[axis]=derivative(field,axis,work);
        Rational energy=0;
        std::array<Polynomial,6> coefficient;
        if(affine)
            for(unsigned i=0;i<coefficient.size();++i)
                coefficient[i]=pullback(affine->entries()[i],powers,work);
        std::array<Polynomial,3> gradient,defect;
        for(unsigned axis=0;axis<3;++axis)
            for(unsigned d=0;d<3;++d)add(gradient[axis],derivatives[d],map.inverse[d][axis],work);
        std::optional<Rt0Flux> projected;
        if(rt0Preview) {
            projected=interpolateFlux(mesh,vertices,map,equilibrium.physicalFlux,work);
            std::copy(projected->preview.begin(),projected->preview.end(),
                      rt0Preview+4*static_cast<std::size_t>(cell));
        }
        const auto& witness=projected?projected->flux:
            (equilibrium.directFlux?equilibrium.physicalFlux:equilibrium.components);
        for(unsigned axis=0;axis<3;++axis) {
            defect[axis]=pullback(witness[axis],powers,work);
            if(equilibrium.directFlux&&affine) {
                for(unsigned j=0;j<3;++j)
                    add(defect[axis],product(coefficient[symmetricIndex[axis][j]],gradient[j],work),-1,work);
            } else add(defect[axis],gradient[axis],equilibrium.directFlux?-equilibrium.diffusion:Rational(-1),work);
        }
        if(!affine) {
            for(const auto& component:defect) {
                energy+=referenceSquareIntegral(component,work);
                checkBits(energy);
            }
            if(equilibrium.directFlux)energy/=equilibrium.diffusion;
            else energy*=equilibrium.diffusion;
        } else if(equilibrium.directFlux) {
            std::array<Polynomial,6> envelope;
            // Inversion is operator convex. Use the same Bernstein weights
            // that represent A to interpolate the inverses of its SPD controls.
            std::array<const double*,4> corners{};
            for(unsigned corner=0;corner<4;++corner)corners[corner]=mesh.GetVertex(vertices[corner]);
            const auto controls=affine->bernstein(corners);
            const auto addInverse=[&](const auto& control,const auto& weight,int factor) {
                const auto inverse=affine->inverse(control);
                for(unsigned i=0;i<inverse.size();++i)add(envelope[i],weight,factor*inverse[i],work);
            };
            for(unsigned corner=0;corner<4;++corner) {
                const auto& barycentric=nodes.lambda[corner];
                if(affine->quadratic())
                    addInverse(controls.vertices[corner],product(barycentric,barycentric,work),1);
                else addInverse(controls.vertices[corner],barycentric,1);
            }
            if(affine->quadratic())for(unsigned edge=0;edge<tensorEdges.size();++edge) {
                const auto [i,j]=tensorEdges[edge];
                addInverse(controls.edges[edge],product(nodes.lambda[i],nodes.lambda[j],work),2);
            }
            energy=weightedEnergy(defect,envelope,work);
        } else energy=weightedEnergy(defect,coefficient,work);
        if(screened) {
            auto residual=pullback(projected?equilibrium.forcingExact:equilibrium.reactionResidual,powers,work);
            if(projected)accumulate(residual,{},projected->divergence);
            const auto coefficient=pullback(screened->polynomial(),powers,work);
            add(residual,product(coefficient,field,work),-1,work);
            Polynomial reciprocalEnvelope;
            // For c > 0, 1/c is convex and the affine coefficient is a
            // barycentric average of its positive vertex values.
            for(unsigned corner=0;corner<4;++corner) {
                const auto value=screened->at(mesh.GetVertex(vertices[corner]));
                add(reciprocalEnvelope,nodes.lambda[corner],1/value,work);
            }
            energy+=referenceIntegral(product(product(residual,residual,work),reciprocalEnvelope,work),work);
            if(energy<0)throw Failure(PENTA_NUMERIC_INTERNAL,"The squared affine reaction certificate is negative.");
            checkBits(energy);
        } else if(equilibrium.reaction>0) {
            auto defect=pullback(equilibrium.state,powers,work);
            add(defect,field,-1,work);
            energy+=equilibrium.reaction*referenceSquareIntegral(defect,work);
            checkBits(energy);
        }
        Rational square=map.determinant*energy;
        if(!robin.empty())for(const auto& face:robin[static_cast<std::size_t>(cell)])
            square+=robinSquaredError(face,mesh,field,equilibrium,work);
        checkBits(square);
        bounds[static_cast<std::size_t>(cell)]=upwardRoot(square);
    }
    // The lift is evaluated exactly on the affine cells. Only the
    // homogeneous correction needs a zero nodal trace in this mode.
    if(certify)nodes.requireTrace(mesh,state,trace,essential,work);
    if(liftedValues)nodes.writeLiftedValues(mesh,state,equilibrium.lift,work,*liftedValues);
    return bounds;
}

void ensureMidpoints(const penta_fem_tetra_result_v1& old,const std::set<Edge>& edges) {
    for(const auto& edge:edges)for(unsigned axis=0;axis<3;++axis) {
        const auto a=old.base.mesh_vertices[3*(edge[0]-1)+axis];
        const auto b=old.base.mesh_vertices[3*(edge[1]-1)+axis];
        if(2*dyadic(std::midpoint(a,b))!=dyadic(a)+dyadic(b))
            throw Failure(PENTA_NUMERIC_DOMAIN,"A certified edge midpoint needs exact binary64 representation to preserve the domain.");
    }
}

int solve(const penta_fem_host_v1* host,const penta_fem_tetra_certified_request_v1* request,
          penta_fem_tetra_adaptive_result_v1* out,char* output,uint64_t capacity) {
    constexpr auto baseSize=offsetof(penta_fem_tetra_certified_request_v1,state_rows);
    if(!request||request->struct_size<baseSize||!out||out->struct_size<sizeof(*out)||
       request->refinement.struct_size<sizeof(request->refinement)||
       request->refinement.tetra.struct_size<sizeof(request->refinement.tetra)||out->tetra.struct_size<sizeof(out->tetra)) {
        text(output,capacity,"Incompatible certified tetrahedral FEM ABI.");
        return PENTA_NUMERIC_VERSION;
    }
    const auto& q=request->refinement;
    auto mesh=q.tetra;
    auto& base=mesh.base;
    constexpr auto stateSize=offsetof(penta_fem_tetra_certified_request_v1,lift_rows);
    const auto stateRows=request->struct_size>=stateSize?request->state_rows:0;
    constexpr auto liftSize=offsetof(penta_fem_tetra_certified_request_v1,diffusion_affine);
    const auto liftRows=request->struct_size>=liftSize?request->lift_rows:0;
    constexpr auto affineSize=offsetof(penta_fem_tetra_certified_request_v1,neumann_gauge);
    const auto affine=request->struct_size>=affineSize?request->diffusion_affine:nullptr;
    constexpr auto gaugeSize=offsetof(penta_fem_tetra_certified_request_v1,forcing_polynomial_rows);
    const auto gauge=request->struct_size>=gaugeSize?request->neumann_gauge:0;
    constexpr auto physicalFluxSize=offsetof(penta_fem_tetra_certified_request_v1,diffusion_quadratic);
    const bool extended=request->struct_size>=physicalFluxSize;
    constexpr auto quadraticSize=offsetof(penta_fem_tetra_certified_request_v1,reaction_affine);
    const auto quadratic=request->struct_size>=quadraticSize?request->diffusion_quadratic:nullptr;
    constexpr auto reactionSize=offsetof(penta_fem_tetra_certified_request_v1,rt0_flux);
    const auto screened=request->struct_size>=reactionSize?request->reaction_affine:nullptr;
    constexpr auto rt0Size=offsetof(penta_fem_tetra_certified_request_v1,robin_rows);
    const auto rt0=request->struct_size>=rt0Size?request->rt0_flux:0;
    const auto robinRows=request->struct_size>=sizeof(*request)?request->robin_rows:0;
    const auto forcingRows=extended?request->forcing_polynomial_rows:0;
    const auto directFlux=extended?request->physical_flux:0;
    if(directFlux>1||forcingRows>maxForcingRows||(forcingRows&&!request->forcing_polynomial)) {
        text(output,capacity,"Unsupported certified physical flux or explicit polynomial load data.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(gauge>1||(gauge&&(mesh.all_dirichlet||mesh.dirichlet_count||base.reaction!=0||
                         base.dirichlet_constant!=0||liftRows||screened))) {
        text(output,capacity,"A certified vertex gauge requires pure Neumann Poisson without a Dirichlet value.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if((affine&&quadratic)||((affine||quadratic)&&base.diffusion!=1)) {
        text(output,capacity,"Use one diffusion model, with scalar diffusion set to one for a tensor request.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(rt0>1||(rt0&&(!screened||!directFlux||!request->rt0_coefficients))) {
        text(output,capacity,"The certified RT0 flux requires affine reaction, physical_flux and output storage.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(robinRows>64||(robinRows&&(!request->robin||!screened||!directFlux||rt0||
                                  mesh.all_dirichlet||gauge||liftRows))) {
        text(output,capacity,"Certified Robin data require affine reaction, global physical_flux and separate nonessential boundary groups.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(screened&&(base.reaction!=0||stateRows||!forcingRows)) {
        text(output,capacity,"Affine reaction requires an independent polynomial load and no constant reaction or state witness.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(!request->flux||!request->flux_rows||request->flux_rows>(directFlux?maxPhysicalFluxRows:maxFluxRows)||
       (mesh.all_dirichlet&&(mesh.dirichlet_count||mesh.neumann_count))||
       !std::isfinite(base.reaction)||base.reaction<0||
       base.dirichlet||base.exact||base.forcing||(base.reaction==0&&stateRows)||
       (base.reaction>0&&(!stateRows||stateRows>maxStateRows||!request->state))) {
        text(output,capacity,"Certified tetrahedral FEM requires consistent group data, a flux, and a state polynomial exactly when constant reaction is positive.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(liftRows&&!mesh.all_dirichlet) {
        text(output,capacity,"Certified mixed boundary data require a constant Dirichlet value.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    if(liftRows&&(liftRows>maxLiftRows||!request->lift||!request->correction_dofs||base.dirichlet_constant!=0)) {
        text(output,capacity,"A quadratic Dirichlet lift requires 1..10 polynomial rows, a correction buffer and zero constant correction boundary data.");
        return PENTA_NUMERIC_ARGUMENT;
    }
    base.forcing=Equilibrium::evaluate;
    out->status=0;
    out->history_count=0;
    out->tetra.boundary_count=0;
    return runVolume(host,&base,&out->tetra.base,output,capacity,[&](VolumeWork& work) {
        penta::fem::detail::VolumeLayout layout;
        if(!penta::fem::detail::tetraCertifiedLayout(q,layout,liftRows!=0)||!std::isfinite(q.tolerance)||q.tolerance<=0||
           !std::isfinite(q.mark_fraction)||q.mark_fraction<=0||q.mark_fraction>1)
            throw Failure(PENTA_NUMERIC_ARGUMENT,"Certified tetrahedral FEM requires P2 or P3, positive tolerance, and bounded refinement options.");
        validateVolume(work,layout,out->tetra.tetrahedra);
        if(!out->indicators||!out->history||out->indicator_capacity<layout.elements||
           out->history_capacity<q.max_refinements+1||(liftRows&&request->correction_capacity<layout.dofs)||
           (rt0&&request->rt0_capacity<4*layout.elements))
            throw Failure(PENTA_NUMERIC_RESOURCE,"Certified tetrahedral FEM output buffers are too small.");
        std::optional<PolynomialDiffusion> conductivity;
        if(affine||quadratic) {
            conductivity.emplace(quadratic?quadratic:affine,quadratic!=nullptr,work);
            conductivity->requirePositive(mesh);
        }
        auto* tensor=conductivity?&*conductivity:nullptr;
        std::optional<AffineReaction> reactionCoefficient;
        if(screened) {
            if(!mesh.vertices)throw Failure(PENTA_NUMERIC_ARGUMENT,"Affine reaction needs a volume mesh with vertices.");
            reactionCoefficient.emplace(screened,work);
            for(std::size_t vertex=0;vertex<mesh.vertex_count;++vertex)
                reactionCoefficient->at(mesh.vertices+3*vertex);
        }
        for(std::size_t i=0;i<robinRows;++i) {
            work.check();
            const auto* row=request->robin+3*i;
            if(!std::isfinite(row[0])||row[0]<1||row[0]>1'000'000||row[0]!=std::floor(row[0])||
               !std::isfinite(row[1])||!(row[1]>0)||!std::isfinite(row[2])||
               !work.robinGroups.try_emplace(static_cast<uint64_t>(row[0]),std::array<double,2>{row[1],row[2]}).second)
                throw Failure(PENTA_NUMERIC_ARGUMENT,"Robin rows require unique positive groups, a positive coefficient and a finite load.");
        }
        auto* reaction=reactionCoefficient?&*reactionCoefficient:nullptr;
        Equilibrium equilibrium(*request,liftRows,work,tensor,directFlux!=0,forcingRows,reaction);
        base.forcing_context=&equilibrium;
        const auto tolerance=dyadic(q.tolerance);
        std::vector<double> bounds,preview;
        if(liftRows)preview.reserve(layout.dofs);
        const VolumeInspector inspector=[&](mfem::Mesh& live,const mfem::GridFunction& state,VolumeField&,VolumeField&,
                                           const std::vector<int>& essential,const std::vector<double>& fluxValues) {
            const auto robin=mesh.all_dirichlet?RobinFaces{}:
                inspectNaturalFlux(work,live,equilibrium,essential,fluxValues,tensor?tensor->degree():0);
            if(work.report.converged||liftRows)
                bounds=inspectField(work,live,state,equilibrium,base.dirichlet_constant,essential,
                                    liftRows?&preview:nullptr,tensor,reaction,
                                    rt0?request->rt0_coefficients:nullptr,robin);
        };
        tetra_adaptive::MeshInput workingMesh;
        for(unsigned level=0;;++level) {
            auto& report=work.report;
            report.residual_norm=report.relative_residual=report.l2_error=report.max_cell_width=0;
            report.has_exact=report.converged=0;
            // Account for the extra polynomial-load evaluations in the numerical solve.
            if(equilibrium.term_count)work.check(mesh.element_count*96*equilibrium.term_count);
            const auto basis=base.order==3?mfem::BasisType::ClosedUniform:mfem::BasisType::GaussLobatto;
            tetra::assemble(work,mesh,out->tetra,inspector,tensor,gauge!=0,reaction,basis);
            if(liftRows) {
                if(preview.size()!=report.dofs)
                    throw Failure(PENTA_NUMERIC_INTERNAL,"The certified lift produced an incomplete nodal preview.");
                std::copy_n(report.dof_values,report.dofs,request->correction_dofs);
                std::copy(preview.begin(),preview.end(),report.dof_values);
            }
            report.estimated_bytes=layout.bytes;
            auto& entry=out->history[out->history_count++];
            entry={report.elements,report.dofs,0,report.converged,report.converged,0,0,report.relative_residual};
            if(!report.converged) {
                out->status=PENTA_FEM_ADAPTIVE_LINEAR_FAILURE;
                return;
            }
            Rational total=0;
            // Sum already upward-rounded cell bounds as exact dyadics. This keeps
            // the global certificate independent of unrelated cell determinants.
            for(std::size_t i=0;i<bounds.size();++i) {
                work.check();
                out->indicators[i]=bounds[i];
                const auto value=dyadic(bounds[i]);
                total+=value*value;
            }
            entry.indicator=upwardRoot(total);
            if(total<=tolerance*tolerance) {
                out->status=PENTA_FEM_ADAPTIVE_TOLERANCE_REACHED;
                return;
            }
            if(level==q.max_refinements) {
                out->status=PENTA_FEM_ADAPTIVE_REFINEMENT_LIMIT;
                return;
            }
            if(mesh.element_count>=layout.elements) {
                out->status=PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT;
                return;
            }
            std::vector<long double> relative;
            relative.reserve(bounds.size());
            for(const auto bound:bounds) {
                work.check();
                const auto value=dyadic(bound);
                const Rational weight=value*value/total;
                relative.push_back(weight.convert_to<long double>());
            }
            const auto marked=tetra_adaptive::mark(work,out->tetra,relative,1,q.mark_fraction);
            entry.marked_cells=marked.count;
            ensureMidpoints(out->tetra,marked.edges);
            auto next=tetra_adaptive::refine(work,out->tetra,marked.edges,layout.elements);
            if(!next) {
                out->status=PENTA_FEM_ADAPTIVE_ELEMENT_LIMIT;
                return;
            }
            workingMesh=std::move(*next);
            workingMesh.bind(mesh);
        }
    });
}

const penta_fem_tetra_certified_api_v1 api{sizeof(penta_fem_tetra_certified_api_v1),
                                         PENTA_FEM_TETRA_CERTIFIED_ABI_V1,&solve};
const penta_fem_tetra_certified_api_v1 liftApi{sizeof(penta_fem_tetra_certified_api_v1),
                                             PENTA_FEM_TETRA_CERTIFIED_ABI_V1_LIFT,&solve};
const penta_fem_tetra_certified_api_v1 mixedApi{sizeof(penta_fem_tetra_certified_api_v1),
                                              PENTA_FEM_TETRA_CERTIFIED_ABI_V1_MIXED,&solve};
const penta_fem_tetra_certified_api_v1 affineDiffusionApi{sizeof(penta_fem_tetra_certified_api_v1),
    PENTA_FEM_TETRA_CERTIFIED_ABI_V1_AFFINE_DIFFUSION,&solve};
const penta_fem_tetra_certified_api_v1 neumannGaugeApi{sizeof(penta_fem_tetra_certified_api_v1),
    PENTA_FEM_TETRA_CERTIFIED_ABI_V1_NEUMANN_GAUGE,&solve};
const penta_fem_tetra_certified_api_v1 physicalFluxApi{sizeof(penta_fem_tetra_certified_api_v1),
    PENTA_FEM_TETRA_CERTIFIED_ABI_V1_PHYSICAL_FLUX,&solve};
const penta_fem_tetra_certified_api_v1 quadraticDiffusionApi{sizeof(penta_fem_tetra_certified_api_v1),
    PENTA_FEM_TETRA_CERTIFIED_ABI_V1_QUADRATIC_DIFFUSION,&solve};
const penta_fem_tetra_certified_api_v1 affineReactionApi{sizeof(penta_fem_tetra_certified_api_v1),
    PENTA_FEM_TETRA_CERTIFIED_ABI_V1_AFFINE_REACTION,&solve};
const penta_fem_tetra_certified_api_v1 robinApi{sizeof(penta_fem_tetra_certified_api_v1),
    PENTA_FEM_TETRA_CERTIFIED_ABI_V1_ROBIN,&solve};
} // namespace tetra_certified
