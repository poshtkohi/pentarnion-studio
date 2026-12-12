std::string_view structureFormat(const std::map<std::string,Value>& fields) {
    const auto found=fields.find("format");
    if(found==fields.end())return {};
    const auto* name=std::get_if<std::string>(&found->second);
    if(name&&(name->starts_with("PentaCore/")||name->starts_with("PentaStructure/")))return *name;
    return {};
}

bool structurePublicField(std::string_view format,std::string_view name) {
    if(format.empty()||name=="format")return true;
    if(format.starts_with("PentaCore/"))return name!="_storage"&&name!="head"&&name!="serial";
    if(format=="PentaStructure/TableColumn-v1")return name=="type"||name=="rows";
    if(format=="PentaStructure/Table-v1")return name=="rows"||name=="columns";
    if(format=="PentaStructure/TableCell-v1"||format=="PentaStructure/Neighbors-v1")return true;
    if(format=="PentaStructure/Tree-v1")return name=="size"||name=="root";
    if(format=="PentaStructure/Trie-v1")return name=="size";
    if(format=="PentaStructure/TrieKeys-v1")return name=="count"||name=="truncated";
    if(format=="PentaStructure/IntervalIndex-v1")return name=="size"||name=="last_id";
    if(format=="PentaStructure/SpatialIndex-v1")return name=="size"||name=="dimension"||name=="last_id";
    if(format=="PentaStructure/DisjointSet-v1")return name=="size"||name=="components";
    return false;
}

std::shared_ptr<const language::ValueSchema> runtimeSchema(const Value& value,std::size_t depth=0) {
    if(depth>32)return {};
    if(const auto* object=std::get_if<ParallelValue>(&value))return (*object)->schema;
    if(const auto* model=std::get_if<MlModelValue>(&value))return (*model)->schema;
    if(const auto* tensor=std::get_if<MlTensorValue>(&value))return (*tensor)->schema;
    auto schema=std::make_shared<language::ValueSchema>();
    if(const auto* definition=std::get_if<UniversalDefinition>(&value)){schema->algebra=*definition;return schema;}
    if(const auto* element=std::get_if<UniversalElement>(&value)){schema->algebra=element->definition();return schema;}
    if(const auto* tensor=std::get_if<TensorValue>(&value)){schema->tensorEntryType=(*tensor)->entryType;schema->algebra=(*tensor)->algebra;schema->shape=(*tensor)->shape;return schema;}
    if(const auto* matrix=std::get_if<UniversalMatrix>(&value)){schema->algebra=(*matrix)->algebra;schema->shape=(*matrix)->fixedShape;return schema;}
    if(const auto* matrix=std::get_if<MatrixValue>(&value)){if((*matrix)->fixedShape.empty())return {};schema->shape=(*matrix)->fixedShape;return schema;}
    if(const auto* series=std::get_if<ArraySeries>(&value)){if(series->schema)*schema=*series->schema;schema->seriesElementType=series->valueType;return schema;}
    if(const auto* series=std::get_if<UniversalSeries>(&value)){schema->algebra=series->algebra;schema->seriesElementType=series->complex?Type::Complex:Type::Element;return schema;}
    if(const auto* function=std::get_if<FunctionValue>(&value)){
        if(function->definition){auto prototype=std::make_shared<language::FunctionDefinition>(*function->definition);prototype->body.clear();prototype->captureNames.clear();schema->function=prototype;}return schema;
    }
    if(const auto* symbolic=std::get_if<SymbolicValue>(&value)){schema->algebra=(*symbolic)->algebra;schema->symbolicComplex=(*symbolic)->complex;return schema;}
    if(const auto* record=std::get_if<RecordValue>(&value)){
        schema->extensionNamespace=(*record)->extensionNamespace;
        if((*record)->objectClass){
            schema->objectTypeName=(*record)->objectTypeName;
            schema->objectValue=!(*record)->objectTypeName;
            schema->objectClass=(*record)->objectView?(*record)->objectView:(*record)->objectClass;
            return schema;
        }
        const auto& fields=(*record)->fields;
        const auto format=structureFormat(fields);
        for(const auto& [name,item]:fields)
            if(structurePublicField(format,name))schema->fields.push_back({name,valueType(item),runtimeSchema(item,depth+1)});
        if(fields.size()==3&&fields.contains("kind")&&fields.contains("value")&&fields.contains("variable_batch")){
            const auto* role=std::get_if<std::string>(&fields.at("kind"));
            const auto* tensor=std::get_if<MlTensorValue>(&fields.at("value"));
            const auto* batch=std::get_if<I>(&fields.at("variable_batch"));
            if(role&&tensor&&batch&&(*role=="input"||*role=="parameter"||*role=="constant")){
                using Kind=language::MlBindingKind;
                schema->mlBinding=*role=="input"?Kind::Input:*role=="parameter"?Kind::Parameter:Kind::Constant;
                auto descriptor=std::make_shared<language::MlTensorSchema>((*tensor)->type());
                if(*role=="input"&&*batch&&descriptor->dimensions&&!descriptor->dimensions->empty())
                    descriptor->dimensions->front().reset();
                schema->ml=std::move(descriptor);
            }
        }
        return schema;
    }
    if(const auto* tuple=std::get_if<TupleValue>(&value)){for(const auto& item:(*tuple)->values)schema->elements.push_back({{},valueType(item),runtimeSchema(item,depth+1)});return schema;}
    return {};
}
