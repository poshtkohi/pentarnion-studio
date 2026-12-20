    // A data-only Studio payload inside the portable versioned checkpoint.
    // Permit only the types used by a mesh, a model and a field solution.
    // No object constructors, file references or executable callbacks.
    struct MpArchive {
        std::string bytes;
        std::size_t offset=0,entries=0,coordinates=0;
        static constexpr std::size_t limit=64U*1024*1024;
        void reserve(std::size_t n) const {
            if (n>limit-bytes.size()) throw std::length_error("Checkpoint exceeds 64 MiB.");
        }
        void put(std::uint64_t v) {
            reserve(8);
            for (int j=0;j<8;++j) bytes.push_back(char((v>>(8*j))&255));
        }
        std::uint64_t get() {
            if (bytes.size()-offset<8) throw std::invalid_argument("Truncated checkpoint.");
            std::uint64_t n=0;
            for (int j=0;j<8;++j) n|=std::uint64_t(static_cast<unsigned char>(bytes[offset++]))<<(8*j);
            return n;
        }
        void text(std::string_view s) {
            if (s.size()>1048576) throw std::length_error("Oversized checkpoint string.");
            put(s.size()); reserve(s.size()); bytes.append(s);
        }
        std::string readText() {
            const auto n=get();
            if (n>1048576 || n>bytes.size()-offset) throw std::invalid_argument("Invalid checkpoint text length.");
            auto s=bytes.substr(offset,n); offset+=n; return s;
        }
        void count(int depth) {
            if (depth>32 || ++entries>100000) throw std::length_error("Checkpoint data nesting or item limit.");
        }
    };
    void mpPack(MpArchive& a,const Value& v,SourceSpan span,int depth=0) {
        tick(span);
        a.count(depth);
        if (const auto* i=std::get_if<I>(&v)) { a.put(0); a.put(std::bit_cast<std::uint64_t>(*i)); }
        else if (const auto* x=std::get_if<double>(&v)) { a.put(1); a.put(std::bit_cast<std::uint64_t>(finite(*x,span))); }
        else if (const auto* s=std::get_if<std::string>(&v)) { a.put(2); a.text(*s); }
        else if (const auto* b=std::get_if<BooleanValue>(&v)) a.put(b->value?3:4);
        else if (const auto* m=std::get_if<MatrixValue>(&v); m && !(*m)->pentarnion) {
            a.put((*m)->logical?6:5);
            a.put((*m)->rows); a.put((*m)->columns);
            for (const auto& p:(*m)->values) {
                if (!(a.coordinates++%1024)) tick(span);
                a.put(std::bit_cast<std::uint64_t>(finite(p.coefficients()[0],span)));
            }
        } else if (auto* data=recordFields(v)) {
            a.put(7); a.put(data->size());
            for (const auto& [k,item]:*data) {a.text(k); mpPack(a,item,span,depth+1);}
        } else throw std::invalid_argument("Unsupported value in multiphysics snapshot.");
    }
    Value mpUnpack(MpArchive& a,SourceSpan span,int depth=0) {
        tick(span);
        a.count(depth);
        const auto type=a.get();
        if (type==0) return std::bit_cast<I>(a.get());
        if (type==1) return finite(std::bit_cast<double>(a.get()),span);
        if (type==2) return a.readText();
        if (type==3 || type==4) return BooleanValue{type==3};
        if (type==5 || type==6) {
            const auto rows=a.get(),cols=a.get();
            const auto limit=options_.maxMatrixElements;
            if (rows>limit || cols>limit || (cols && rows>limit/cols) ||
                rows*cols>(a.bytes.size()-a.offset)/8 || rows*cols>8000000-a.coordinates)
                throw std::length_error("Checkpoint array exceeds the matrix or file budget.");
            a.coordinates+=rows*cols;
            std::vector<double> data(rows*cols);
            for (auto& v:data) {
                v=finite(std::bit_cast<double>(a.get()),span);
                if (type==6 && v!=0 && v!=1) throw std::invalid_argument("Invalid checkpoint logical data.");
            }
            return numericResult(data,rows,cols,1,span,false,type==6);
        }
        if (type!=7) throw std::invalid_argument("Unknown checkpoint value type.");
        const auto n=a.get();
        if (n>128) throw std::length_error("Too many checkpoint record fields.");
        MpFields fields;
        for (std::size_t i=0;i<n;++i) {
            auto key=a.readText();
            if (key.empty() || key.size()>256 || !fields.emplace(key,mpUnpack(a,span,depth+1)).second)
                throw std::invalid_argument("Invalid checkpoint field name.");
        }
        return makeRecord(std::move(fields),span);
    }

    Value mpFile(const std::string& name,const std::vector<Value>& args,const MpFields* opts,SourceSpan span) {
        if (options_.uiRestoringWorksheet) rejectWorksheetControlSetup(span);
        if (tasks::currentTaskId()) fail("R2702","Use checkpoints in the owning script.",span);
        filesystem_ops::Context io;
        io.base=options_.dataDirectory;
        io.checkpoint=[&]{tick(span);};
        const std::string schema="Pentarnion.MPSolution/1";
        MpArchive archive;
        if (name=="mpsave") {
            mpKeys(opts,{"overwrite"});
            const auto* solution=mpRecord(args[0],"MPSolution-1");
            if (!extraOption(solution,"times") || extraOption(solution,"original_order"))
                throw std::invalid_argument("Save a transient domain solution. Use domains=1 for legacy fields.");
            MpFields data;
            for (auto k:{"field","solutions","times","support_model","study_settings","parameter_state","step_times",
                         "timesteps","iterations_per_step","orders","errors","events","event_times","event_indices",
                         "rejected_steps","error_failures","convergence_failures","mesh","adapt_history","flow_frames"})
                if (auto* value=extraOption(solution,k)) data.emplace(k,*value);
            if (solution->contains("motion_kind")) {
                if (!solution->contains("motion_frames") || mpOption(solution,"mode")!="transient")
                    throw std::invalid_argument("Save the complete transient motion result.");
                mpPack(archive,args[0],span);
            } else mpPack(archive,makeRecord(std::move(data),span),span);
            mp::Checkpoint c;
            c.compatibility=schema;
            c.time=real(mpGet(solution,"time"),span);
            c.payload=std::move(archive.bytes);
            const auto bytes=mp::encodeCheckpoint(c,io.maxBytes,io.checkpoint);
            filesystem_ops::writeBytes(io,filesystemPath(args[1],span),
                {reinterpret_cast<const std::uint8_t*>(bytes.data()),bytes.size()},mpFlag(opts,"overwrite",false,span));
            return I(0);
        }
        const auto input=filesystem_ops::readBytes(io,filesystemPath(args[0],span));
        auto checkpoint=mp::decodeCheckpoint({reinterpret_cast<const char*>(input.data()),input.size()},
                                             schema,io.maxBytes,io.checkpoint);
        archive.bytes=std::move(checkpoint.payload);
        const auto packed=mpUnpack(archive,span);
        const auto* data=recordFields(packed);
        if (data && data->contains("motion_kind")) {
            mpRecord(packed,"MPSolution-1");
            if (archive.bytes.size()!=archive.offset || real(mpGet(data,"time"),span)!=checkpoint.time ||
                !mpIsMotion(mpText(mpGet(data,"motion_kind"))) || !recordFields(mpGet(data,"motion_frames")) ||
                !recordFields(mpGet(data,"study_settings")) || mpNumbers(mpGet(data,"times"),span,120).back()!=checkpoint.time)
                throw std::invalid_argument("Invalid motion checkpoint.");
            return packed;
        }
        const auto* all=recordFields(mpGet(data,"solutions"));
        auto main=*mpRecord(mpGet(all,mpText(mpGet(data,"field"))),"MPSolution-1");
        if (archive.bytes.size()!=archive.offset || real(mpGet(&main,"time"),span)!=checkpoint.time)
            throw std::invalid_argument("Invalid checkpoint time or trailing data.");
        for (const auto& [k,v]:*data) main[k]=v;
        const auto component=mpText(mpGet(&main,"component"));
        const auto model=mpRestore(mpRecord(mpGet(&main,"support_model"),"MPModel-1"),component,span);
        if (model.components.empty() || !recordFields(mpGet(&main,"parameter_state")) ||
            !recordFields(mpGet(&main,"study_settings"))) throw std::invalid_argument("Missing checkpoint model.");
        return makeRecord(std::move(main),span);
    }
