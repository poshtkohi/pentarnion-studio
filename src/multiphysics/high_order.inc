    // Part of Engine. This branch compiles the same checked physical laws
    // as the original vertex scheme. Only the finite element spaces and
    // the way weak terms are integrated differ.
    const Space& getSpace(const Domain& d,const std::vector<int>& orders) {
        auto [it,fresh]=spaces.try_emplace({&d,orders});
        if (fresh) {
            budget(d.elements.size(),sizeof(SpaceElement)+sizeof(DomainElement)+384);
            budget(d.points.size(),160);
            if (orders.size()==1) it->second=buildSpace(c,d,orders[0],check);
            else it->second=buildSpace(c,d,orders,check);
        }
        return it->second;
    }

    const auto& ruleFor(const Geometry& g) const {
        return quadrature(g.dim,higher->quadrature?higher->quadrature:(g.order==2?7:5));
    }

    // Diagonal entries of M are positive even though the integrated P2
    // vertex shapes can be zero or negative. Use the diagonal solely to
    // identify differential rows. Retain the signed moments for stored
    // quantities. The residual and Jacobian use the full consistent M.
    void initialiseHigher(Block& b) {
        const auto& s=*b.space;
        const auto& f=*b.field;
        for (Id l=0;l<s.elements.size();++l) {
            poll(check,l);
            const auto& e=s.elements[l];
            const auto capacity=b.laws[b.lawByElement[l]].capacity;
            for (const auto& q:ruleFor(e.geometry)) {
                const auto shape=evaluateSpace(e,q.bary);
                const double w=q.weight*shape.measure;
                for (int i=0;i<e.count;++i) {
                    const Id local=e.nodes[i];
                    const double v=shape.values[i];
                    b.testWeight[local]+=w*v*v;
                    b.mass[local]+=capacity*w*v*v;
                    b.storage[local]+=capacity*w*v;
                }
            }
        }
        need(f.initial.size()<=1 || f.initial.size()==s.points.size(),
             "Initial data length differs from FE space.");
        std::optional<Law> init;
        if (!f.initialExpression.empty()) {
            init=formula(f.initialExpression);
            need(init->uses.empty() && f.initial.empty(),"Use a position/time formula or numeric initial data.");
        }
        std::array<double,16> state{};
        for (Id i=0;i<s.points.size();++i) {
            poll(check,i);
            const auto value=init?init->formula->evaluate(s.points[i],now,{state.data(),count}):
                f.initial.empty()?0.:f.initial[f.initial.size()==1?0:i];
            finite(value); finite(b.mass[i]); finite(b.storage[i]);
            need(b.testWeight[i]>0,"Missing support for a finite element DOF.");
            x[b.offset+i]=value;
        }
    }

    // Restrict a field to the ordered vertices and edges of a volume,
    // surface or interface element. Two different fields can occupy
    // identical positions but never share an algebraic row.
    SpaceElement restriction(Id field,const Space& site,Id row) const {
        const auto& b=blocks[field];
        const auto& s=*b.space;
        const auto& cell=site.domain.elements[row];
        const auto n=site.domain.corners;
        SpaceElement e;
        e.geometry=site.elements[row].geometry;
        e.measure=site.elements[row].measure;
        e.count=n;
        std::array<Id,4> v{};
        for (int i=0;i<n;++i) {
            v[i]=site.domain.vertices[cell.cell.nodes[i]];
            e.nodes[i]=index(field,v[i]);
        }
        int edge=0;
        for (int i=0;i<n;++i) for (int j=i+1;j<n;++j,++edge) {
            const auto [a,d]=std::minmax(v[i],v[j]);
            const auto found=s.edges.find({a,d});
            if (found==s.edges.end()) continue;
            e.order=2;
            e.edgeSlots[edge]=e.count;
            e.nodes[e.count++]=b.offset+found->second;
        }
        return e;
    }

    void prescribeHigher() {
        std::fill(fixed.begin(),fixed.end(),false);
        std::array<double,16> blank{};
        for (const auto& f:faces) if (f.type=="fixed") {
            const auto& b=blocks[f.a];
            for (Id l=0;l<f.space->elements.size();++l) {
                poll(check,l);
                const auto face=restriction(f.a,*f.space,l);
                for (int i=0;i<face.count;++i) {
                    const Id id=face.nodes[i];
                    const auto& point=b.space->points[id-b.offset];
                    const auto& law=f.rate;
                    const auto value=law.formula ?
                        law.scale*law.formula->evaluate(point,now,{blank.data(),count}) : law.constant;
                    finite(value);
                    if (fixed[id]) need(std::abs(x[id]-value)<=1e-12*(1+std::abs(value)),
                                        "Conflicting fixed data at shared DOF.");
                    fixed[id]=true;
                    x[id]=value;
                    // For IDAS, the free-row residual contains M_fc g'(t)
                    // even when the prescribed rows themselves are algebraic.
                    if (time && law.formula && b.mass[id-b.offset]>0)
                        boundaryRate[id]=law.scale*law.formula->timeDerivative(point,now,{blank.data(),count});
                }
            }
        }
    }

    // A small dense tangent per element avoids adding one sparse entry
    // per quadrature point. Only fields used by this law are included.
    struct Patch {
        Engine& engine;
        const Space* site=nullptr;
        Id row=0,n=0;
        std::array<bool,16> included{};
        std::array<Id,16> first{};
        std::vector<Id> fields,rows;
        std::array<SpaceElement,16> cell{};
        std::array<BasisPoint,16> shape{};
        std::array<Sample,16> state{};
        std::array<double,16> values{};
        std::vector<double> tangent;
        Point point{};
        double weight=0;

        explicit Patch(Engine& e):engine(e) {}
        void reset(const Space& s,Id l) {
            site=&s; row=l;
            included.fill(false);
            fields.clear(); rows.clear();
        }
        void include(Id f) {
            if (included[f]) return;
            fields.push_back(f);
            included[f]=true;
            first[f]=rows.size();
            auto& local=cell[f];
            local=engine.restriction(f,*site,row);
            rows.insert(rows.end(),local.nodes.begin(),local.nodes.begin()+local.count);
        }
        void add(Id f,int i,Id g,int j,double value) {
            tangent[(first[f]+i)*n+first[g]+j]+=value;
        }
        void sample(const Bary& bary) {
            for (Id f:fields) {
                const auto& e=cell[f];
                auto& s=shape[f];
                s=evaluateSpace(e,bary);
                const auto anchor=engine.x[e.nodes[0]];
                Sample u{anchor,{}};
                for (int i=1;i<e.count;++i) {
                    const double delta=engine.x[e.nodes[i]]-anchor;
                    u.value+=s.values[i]*delta;
                    for (int k=0;k<engine.mesh.dimension;++k)
                        u.gradient[k]+=s.gradients[i][k]*delta;
                }
                values[f]=u.value;
                state[f]=u;
            }
            point=shape[fields.front()].point;
        }
        template<class F> void integrate(F&& assemblePoint) {
            n=rows.size();
            if (engine.jacobian) tangent.assign(n*n,0.);
            for (const auto& q:engine.ruleFor(site->elements[row].geometry)) {
                sample(q.bary);
                weight=q.weight*shape[fields.front()].measure;
                assemblePoint();
            }
            if (engine.jacobian) for (Id i=0;i<n;++i)
                for (Id j=0;j<n;++j) {
                    const auto v=tangent[n*i+j];
                    if (v!=0) engine.entry(rows[i],rows[j],v);
                }
        }

        Value lawValue(const Law& law) const {
            Value v;
            if (!law.formula) { v.number=law.constant; return v; }
            try {
                v.number=law.scale*law.formula->evaluate(point,engine.now,{values.data(),engine.count},
                    {v.derivative.data(),engine.jacobian?engine.count:0});
            } catch (const std::domain_error& error) {
                throw coupled_detail::InvalidTrial(error.what());
            }
            if (engine.jacobian) for (auto j:law.uses) v.derivative[j]*=law.scale;
            finite(v.number);
            return v;
        }
        // Scalar load shared by reactions, boundary laws, exchanges
        // and thermal deposition at a resistive joint.
        void load(Id f,const Value& q,double multiplier) {
            for (int i=0;i<cell[f].count;++i) {
                const double w=weight*multiplier*shape[f].values[i];
                engine.residual[cell[f].nodes[i]]+=w*q.number;
                if (engine.jacobian) for (auto g:fields) if (q.derivative[g]!=0)
                    for (int j=0;j<cell[g].count;++j)
                        add(f,i,g,j,w*q.derivative[g]*shape[g].values[j]);
            }
        }
    };

    static double product(const Point& a,const Point& b) {
        return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
    }

    // For facet i the scaled outward normal is -d |K| grad(lambda_i)
    // with normalized reference quadrature. This cofactor identity also
    // holds pointwise on a curved isoparametric cell, for either winding.
    void recoverFaceFlux(Patch& p,Id f) {
        const Id l=p.row;
        const auto& block=blocks[f];
        const auto& law=block.laws[block.lawByElement[l]].law;
        const auto& g=p.site->elements[l].geometry;
        auto& recovered=out.fields[f].faceFlux[l];
        const auto& rule=quadrature(g.dim-1,higher->quadrature?higher->quadrature:(g.order==2?7:5));
        for (int face=0;face<=g.dim;++face) {
            double flux=0;
            for (const auto& q:rule) {
                Bary bary{};
                for (int i=0,j=0;i<=g.dim;++i)
                    if (i!=face) bary[i]=q.bary[j++];
                p.sample(bary);
                const auto mapped=mapGeometry(g,bary);
                ElementResponse value;
                evaluateLaw(law,mesh.dimension,f,p.point,now,{p.state.data(),count},false,false,value);
                flux-=q.weight*g.dim*mapped.measure*product(mapped.gradients[face],value.flux);
            }
            finite(flux);
            recovered[face]=flux;
        }
    }

    void transportHigher(Patch& p,Id f,bool recover,StateView rate,double cj,const TimeWeights& weights) {
        const auto& block=blocks[f];
        const auto& space=*block.space;
        const auto receiver=heat[f];
        const bool dynamic=!rate.empty() || step;
        const double multiplier=rate.empty()?weights.a:cj;
        for (Id l=0;l<space.elements.size();++l) {
            if ((l&31)==0) poll(check);
            const auto& law=block.laws[block.lawByElement[l]];
            p.reset(space,l);
            for (auto j:law.inputs) p.include(j);
            if (receiver!=none) p.include(receiver);
            const auto& e=p.cell[f];
            const double cap=dynamic?law.capacity:0;
            std::array<double,10> derivative{};
            if (cap) for (int i=0;i<e.count;++i) {
                const auto row=e.nodes[i];
                if (!rate.empty()) derivative[i]=fixed[row]?boundaryRate[row]:rate[row];
                else derivative[i]=weights.a*(x[row]-prev[row])-weights.b*(prev[row]-older[row]);
            }
            Point flux{};
            double generated=0,power=0;
            p.integrate([&]{
                ElementResponse response;
                try {
                    evaluateLaw(law.law,mesh.dimension,f,p.point,now,{p.state.data(),count},
                                jacobian,receiver!=none,response);
                } catch (const std::domain_error& error) {
                    throw coupled_detail::InvalidTrial(block.field->name+": "+error.what());
                }
                const auto& test=p.shape[f];
                const double w=p.weight;
                double storage=0;
                if (cap) for (int i=0;i<e.count;++i) storage+=cap*test.values[i]*derivative[i];
                for (int i=0;i<e.count;++i) {
                    const double v=test.values[i];
                    const auto& g=test.gradients[i];
                    residual[e.nodes[i]]+=w*(v*(storage-response.source)-product(g,response.flux));
                    if (!jacobian) continue;
                    for (Id a:law.inputs) {
                        const auto& trial=p.shape[a];
                        const auto& partial=response.jac[a];
                        const auto scalar=v*((a==f?cap*multiplier:0)-partial.sourceValue)
                                          -product(g,partial.fluxValue);
                        Point gradient{};
                        for (int t=0;t<mesh.dimension;++t) {
                            gradient[t]=-v*partial.sourceGradient[t];
                            for (int k=0;k<mesh.dimension;++k)
                                gradient[t]-=g[k]*partial.fluxGradient[3*k+t];
                        }
                        for (int j=0;j<p.cell[a].count;++j)
                            p.add(f,i,a,j,w*(scalar*trial.values[j]+product(gradient,trial.gradients[j])));
                    }
                }
                if (receiver!=none) {
                    const auto& t=p.cell[receiver];
                    for (int i=0;i<t.count;++i) {
                        const double wv=w*p.shape[receiver].values[i];
                        residual[t.nodes[i]]-=wv*response.power;
                        if (jacobian) for (Id a:law.inputs) {
                            const auto& partial=response.powerJac[a];
                            const auto& trial=p.shape[a];
                            for (int j=0;j<p.cell[a].count;++j)
                                p.add(receiver,i,a,j,-wv*(partial.value*trial.values[j]+
                                    product(partial.gradient,trial.gradients[j])));
                        }
                    }
                }
                if (recover) {
                    for (int k=0;k<mesh.dimension;++k) flux[k]+=w*response.flux[k];
                    generated+=w*response.source;
                    power+=w*response.power;
                }
            });
            if (recover) {
                for (auto& a:flux) a/=e.measure;
                out.fields[f].flux[l]=flux;
                if (space.domain.location==Entity::Region) recoverFaceFlux(p,f);
                out.sources[f][l]+=generated/e.measure;
                if (receiver!=none) {
                    const auto parent=space.domain.elements[l].parent;
                    const auto target=blocks[receiver].support->elementOf.at(parent);
                    out.sources[receiver][target]+=power/blocks[receiver].space->elements[target].measure;
                    out.fields[receiver].jouleBulk+=power;
                }
            }
        }
    }

    void reactionHigher(Patch& p,const ReactionRule& r,bool recover) {
        const auto& s=*blocks[r.participants.front()].space;
        for (Id l=0;l<s.elements.size();++l) {
            poll(check,l);
            p.reset(s,l);
            for (auto i:r.participants) p.include(i);
            for (auto i:r.rate.uses) p.include(i);
            double integrated=0;
            p.integrate([&]{
                const auto q=p.lawValue(r.rate);
                for (Id i=0;i<r.participants.size();++i)
                    p.load(r.participants[i],q,-r.coefficients[i]);
                if (recover) integrated+=p.weight*q.number;
            });
            if (recover) for (Id i=0;i<r.participants.size();++i)
                out.sources[r.participants[i]][l]+=r.coefficients[i]*integrated/s.elements[l].measure;
        }
    }

    void faceHigher(Patch& p,const FaceRule& f,bool recover) {
        if (f.type=="fixed") return;
        const bool transfer=f.type=="transfer";
        const auto ta=heat[f.a],tb=transfer?heat[f.b]:none;
        for (Id l=0;l<f.space->elements.size();++l) {
            poll(check,l);
            p.reset(*f.space,l);
            p.include(f.a);
            if (transfer) p.include(f.b);
            if (transfer && ta!=none) {
                p.include(ta);
                p.include(tb);
            }
            for (auto j:f.rate.uses) p.include(j);
            for (auto j:f.coefficient.uses) p.include(j);
            p.integrate([&]{
                auto q=p.lawValue(f.rate);
                if (transfer) {
                    // Both traces see the same physical rate at each point,
                    // even with different polynomial orders on opposite sides.
                    p.load(f.a,q,1.);
                    p.load(f.b,q,-1.);
                    exchange[f.a]-=q.number*p.weight;
                    exchange[f.b]+=q.number*p.weight;
                    if (ta==none) return;
                    const double drop=p.values[f.a]-p.values[f.b];
                    Value power=q;
                    power.number*=drop;
                    for (auto& v:power.derivative) v*=drop;
                    power.derivative[f.a]+=q.number;
                    power.derivative[f.b]-=q.number;
                    const auto deposit=[&](Id target,double share){
                        p.load(target,power,-share);
                        if (recover) out.fields[target].jouleContact+=share*p.weight*power.number;
                    };
                    if (ta==tb) deposit(ta,1.);
                    else { deposit(ta,.5); deposit(tb,.5); }
                } else {
                    if (f.type=="robin") {
                        const auto k=p.lawValue(f.coefficient);
                        if (k.number<0) throw coupled_detail::InvalidTrial("Negative Robin coefficient.");
                        const double delta=q.number-p.values[f.a];
                        for (Id j=0;j<count;++j)
                            q.derivative[j]=k.derivative[j]*delta+k.number*(q.derivative[j]-(j==f.a?1:0));
                        q.number=k.number*delta;
                    }
                    p.load(f.a,q,-1.);
                }
            });
        }
    }

    void assembleHigher(bool recover,StateView rate,double cj,const TimeWeights& weights) {
        Patch patch(*this);
        for (Id j=0;j<count;++j) transportHigher(patch,j,recover,rate,cj,weights);
        for (const auto& r:reactions) reactionHigher(patch,r,recover);
        for (const auto& f:faces) faceHigher(patch,f,recover);
    }
