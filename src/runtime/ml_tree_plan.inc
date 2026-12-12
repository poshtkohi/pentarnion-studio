    // The host plan contains only indexed structural features. Outcomes, labels,
    // identities' target metadata and exact witnesses are never plan inputs.
    Value mlTreePlan(const std::vector<Value>& args,SourceSpan span) {
        struct Node {
            std::size_t left=0,right=0,token=0;
        };
        struct Term {
            std::size_t root;
            double coefficient;
        };
        struct Page {
            std::vector<Node> nodes;
            std::vector<Term> terms;
        };
        const auto invalid=[&](const char* message) {
            fail("R2784",message,span);
        };
        const auto vector=[&](std::size_t axis)->const detail::DenseMatrix& {
            const auto* item=std::get_if<MatrixValue>(&args[axis]);
            if(!item||!*item||(*item)->pentarnion||(*item)->logical||((*item)->rows!=1&&(*item)->columns!=1))
                invalid("Packed ML trees use real row or column vectors.");
            return **item;
        };
        const auto length=[](const auto& matrix){return matrix.values.size();};
        const auto at=[](const auto& matrix,std::size_t index){return matrix.values[index].coefficients()[0];};
        const auto index=[&](double value,std::size_t limit,const char* message) {
            if(!std::isfinite(value)||value<0.0||value>static_cast<double>(limit)||std::trunc(value)!=value)
                invalid(message);
            return static_cast<std::size_t>(value);
        };
        const auto& options=mlFields(args.back(),span);
        mlOptions(options,{"vocabulary","width","depth","terms"},span);
        const auto vocabulary=static_cast<std::size_t>(mlCount(options,"vocabulary",0,1,256,span));
        const auto padding=static_cast<std::size_t>(mlCount(options,"width",0,0,128,span));
        const auto depthLimit=static_cast<std::size_t>(mlCount(options,"depth",32,0,32,span));
        const auto termPadding=static_cast<std::size_t>(mlCount(options,"terms",0,0,128,span));

        const auto& kind=vector(0);
        const auto& left=vector(1);
        const auto& right=vector(2);
        const auto& token=vector(3);
        const auto& nodeOffsets=vector(4);
        const auto& roots=vector(5);
        const auto& coefficients=vector(6);
        const auto& termOffsets=vector(7);
        const auto nodeCount=length(kind),termCount=length(roots);
        if(nodeCount!=length(left)||nodeCount!=length(right)||nodeCount!=length(token)||
            termCount!=length(coefficients)||length(nodeOffsets)!=length(termOffsets)||length(nodeOffsets)<2)
            invalid("Packed tree node, term and sample offset vectors have inconsistent lengths.");
        const auto offsets=[&](const auto& source,std::size_t count) {
            std::vector<std::size_t> boundaries;
            boundaries.reserve(length(source));
            for(std::size_t i=0;i<length(source);++i){
                const auto oneBased=index(at(source,i),count+1,"Packed tree offsets must be one-based integers ending at count+1.");
                if(!oneBased||(i&&oneBased<=boundaries.back()+1))
                    invalid("Packed tree offsets must be strictly increasing and each sample must have nodes and terms.");
                boundaries.push_back(oneBased-1);
            }
            if(boundaries.front()!=0||boundaries.back()!=count)
                invalid("Packed tree offsets must begin at 1 and end at count+1.");
            return boundaries;
        };
        const auto nodesBySample=offsets(nodeOffsets,nodeCount);
        const auto termsBySample=offsets(termOffsets,termCount);
        const auto samples=nodesBySample.size()-1;
        if(samples>256)fail("R2783","The packed ML tree plan supports at most 256 samples.",span);
        auto width=padding,termSlots=termPadding;
        std::size_t actualDepth=0;
        std::vector<Page> pages;
        pages.reserve(samples);
        for(std::size_t sample=0;sample<samples;++sample){
            const auto begin=nodesBySample[sample],end=nodesBySample[sample+1];
            const auto first=termsBySample[sample],last=termsBySample[sample+1];
            const auto nodeLength=end-begin,termLength=last-first;
            if(nodeLength>(padding?padding:128)||termLength>(termPadding?termPadding:128))
                invalid("A packed ML tree sample exceeds its checked node or term capacity.");
            width=std::max(width,nodeLength);
            termSlots=std::max(termSlots,termLength);
            auto& page=pages.emplace_back();
            page.nodes.reserve(nodeLength);
            page.terms.reserve(termLength);
            std::vector<std::size_t> depth(nodeLength);
            for(std::size_t g=begin;g<end;++g){
                tick(span);
                const auto operation=index(at(kind,g),2,"Packed ML tree node kind must be 1 (leaf) or 2 (binary product).");
                const auto lhs=index(at(left,g),nodeCount,"Packed ML tree child index is outside the batch.");
                const auto rhs=index(at(right,g),nodeCount,"Packed ML tree child index is outside the batch.");
                const auto symbol=index(at(token,g),vocabulary,"Packed ML tree embedding index is outside the vocabulary.");
                if(operation==1){
                    if(lhs||rhs||!symbol)invalid("An ML tree leaf needs a one-based embedding token and two zero children.");
                    page.nodes.push_back({0,0,symbol});
                }else{
                    if(operation!=2||symbol||lhs<=begin||rhs<=begin||lhs>g||rhs>g)
                        invalid("An ordered ML product needs two earlier children in the same sample and token 0.");
                    const auto localLeft=lhs-1-begin,localRight=rhs-1-begin;
                    const auto level=1+std::max(depth[localLeft],depth[localRight]);
                    if(level>depthLimit)invalid("The ML tree's child-before-parent schedule exceeds its depth limit.");
                    depth[g-begin]=level;
                    actualDepth=std::max(actualDepth,level);
                    page.nodes.push_back({localLeft,localRight,0});
                }
            }
            std::vector<bool> reachable(nodeLength);
            for(std::size_t g=first;g<last;++g){
                tick(span);
                const auto root=index(at(roots,g),nodeCount,"Packed ML tree root index is outside the batch.");
                const auto weight=at(coefficients,g);
                if(root<=begin||root>end)invalid("Each packed ML tree root must belong to its own sample.");
                if(!std::isfinite(weight)||weight==0.0)
                    invalid("Every ML polynomial term requires a finite nonzero numeric weight.");
                const auto localRoot=root-1-begin;
                page.terms.push_back({localRoot,weight});
                reachable[localRoot]=true;
            }
            for(std::size_t i=nodeLength;i>0;--i){
                const auto local=i-1;
                if(!reachable[local])invalid("A packed ML tree node is disconnected from every root in its sample.");
                const auto& node=page.nodes[local];
                if(!node.token){reachable[node.left]=true;reachable[node.right]=true;}
            }
        }
        const std::vector<std::size_t> tokenShape{samples,width,vocabulary};
        const std::vector<std::size_t> childShape{samples,width,width};
        const std::vector<std::size_t> branchShape{samples,width,1};
        const std::vector<std::size_t> rootShape{samples,1,width};
        const std::vector<std::size_t> termRootShape{samples,termSlots,width};
        const std::vector<std::size_t> termWeightShape{samples,1,termSlots};
        const auto tokenCells=checkedTensorCount(tokenShape,1,span);
        const auto childCells=checkedTensorCount(childShape,1,span);
        const auto branchCells=checkedTensorCount(branchShape,1,span);
        const auto rootCells=checkedTensorCount(rootShape,1,span);
        const auto termRootCells=checkedTensorCount(termRootShape,1,span);
        const auto termWeightCells=checkedTensorCount(termWeightShape,1,span);
        if(tokenCells+2*childCells+branchCells+rootCells+termRootCells+termWeightCells>mlTensorByteLimit()/sizeof(double))
            fail("R2783","The packed ML tree feature plan exceeds the workspace allocation budget.",span);
        std::vector<double> tokens(tokenCells),leftMap(childCells),rightMap(childCells),branches(branchCells),
            rootMap(rootCells),termRootMap(termRootCells),termWeights(termWeightCells);
        for(std::size_t sample=0;sample<samples;++sample){
            tick(span);
            const auto cell=[&](std::size_t i,std::size_t j,std::size_t leading){
                // Studio native tensor storage is column-major with sample fastest.
                return sample+samples*(i+leading*j);
            };
            const auto& page=pages[sample];
            for(std::size_t n=0;n<page.nodes.size();++n){
                const auto& node=page.nodes[n];
                if(node.token)tokens[cell(n,node.token-1,width)]=1.0;
                else{
                    leftMap[cell(n,node.left,width)]=1.0;
                    rightMap[cell(n,node.right,width)]=1.0;
                    branches[cell(n,0,width)]=1.0;
                }
            }
            for(std::size_t t=0;t<page.terms.size();++t){
                const auto& term=page.terms[t];
                auto& coefficient=rootMap[cell(0,term.root,1)];
                coefficient+=term.coefficient;
                if(!std::isfinite(coefficient))invalid("A merged ML root weight exceeds finite floating-point range.");
                termRootMap[cell(t,term.root,termSlots)]=1.0;
                termWeights[cell(0,t,1)]=term.coefficient;
            }
        }
        const auto toTensor=[&](const auto& shape,auto& entries) {
            return tensorValue(Type::Real,{},1.0,shape,std::move(entries),span);
        };
        return makeRecord({{"tokens",toTensor(tokenShape,tokens)},{"left",toTensor(childShape,leftMap)},
            {"right",toTensor(childShape,rightMap)},{"branches",toTensor(branchShape,branches)},
            {"roots",toTensor(rootShape,rootMap)},{"term_roots",toTensor(termRootShape,termRootMap)},
            {"term_weights",toTensor(termWeightShape,termWeights)},{"samples",I(samples)},
            {"width",I(width)},{"depth",I(actualDepth)},{"terms",I(termSlots)},{"vocabulary",I(vocabulary)}},span);
    }

