    using SerializationJson = nlohmann::json;

    struct SerializationBudget {
        std::size_t values = 100000;
        std::size_t coordinates = 1000000;
        std::size_t text = 8 * 1024 * 1024;
        std::map<const language::ObjectClass*,std::string> classes;
    };

    static void serializationCharge(std::size_t& remaining, std::size_t count, SourceSpan span) {
        if (count > remaining) fail("R2890","The serialized value exceeds its data budget.",span);
        remaining -= count;
    }

    void serializationNode(SerializationBudget& budget, std::size_t depth, SourceSpan span) {
        tick(span);
        if (depth > 32) fail("R2890","Serialized values can be nested up to 32 levels.",span);
        serializationCharge(budget.values,1,span);
    }

    static void serializationKeys(const SerializationJson& entry,
                                  std::initializer_list<std::string_view> keys, SourceSpan span) {
        if (entry.is_object() && entry.size() == keys.size()) {
            for (const auto key : keys)
                if (!entry.contains(std::string(key))) fail("R2890","Invalid serialized value fields.",span);
            return;
        }
        fail("R2890","Invalid serialized value fields.",span);
    }

    static std::string_view serializationText(const SerializationJson& item, SourceSpan span) {
        if (!item.is_string()) fail("R2890","A serialized text field must be a string.",span);
        return item.get_ref<const std::string&>();
    }

    static double serializationReal(const SerializationJson& item, SourceSpan span) {
        if (!item.is_number()) fail("R2890","A serialized coordinate must be numeric.",span);
        const auto number = item.get<double>();
        if (!std::isfinite(number)) fail("R2890","A serialized coordinate must be finite.",span);
        return number;
    }

    static bool serializableTensorEntry(Type type) {
        return type == Type::Real || type == Type::Complex || type == Type::Pentarnion || type == Type::Element;
    }

    static bool serializableLeaf(Type type) {
        switch (type) {
        case Type::Integer: case Type::Boolean: case Type::Real: case Type::Complex: case Type::String:
        case Type::IntegerRange: case Type::RealRange: case Type::Pentarnion: case Type::Algebra:
        case Type::Element: case Type::RealMatrix: case Type::LogicalMatrix: case Type::PentarnionMatrix:
        case Type::ElementMatrix: case Type::Tensor:
            return true;
        default:
            return false;
        }
    }

    SerializationJson serializationSchema(const std::shared_ptr<const language::ValueSchema>& schema,
                                          std::size_t depth, SourceSpan span) {
        if (!schema) return nullptr;
        if (depth > 32) fail("R2890","A class field signature is nested too deeply.",span);
        tick(span);
        SerializationJson identity = {{"shape",schema->shape},{"tensor_entry",language::typeName(schema->tensorEntryType)}};
        if (schema->algebra) identity["algebra"] = schema->algebra->hash();
        if (const auto object = schema->objectClass.lock()) identity["class"] = object->name;
        for (const auto& field : schema->fields)
            identity["fields"][field.name] = {language::typeName(field.type),serializationSchema(field.schema,depth+1,span)};
        for (const auto& entry : schema->elements)
            identity["elements"].push_back({entry.name,language::typeName(entry.type),serializationSchema(entry.schema,depth+1,span)});
        return identity;
    }

    SerializationJson serializationMethod(const std::shared_ptr<const language::FunctionDefinition>& fn, SourceSpan span) {
        if (!fn || !fn->origin || !fn->origin->source)
            fail("R2890","The class definition lacks its checked source identity.",span);
        const std::string_view source = *fn->origin->source;
        if (fn->span.offset > source.size() || fn->span.length > source.size()-fn->span.offset)
            fail("R2890","The class definition has an invalid source identity.",span);
        auto definition = source.substr(fn->span.offset,fn->span.length);
        std::string normalized;
        if (definition.find("\r\n") != definition.npos) {
            normalized.reserve(definition.size());
            for (std::size_t n = 0; n < definition.size(); ++n) {
                if (definition[n] == '\r' && n+1 < definition.size() && definition[n+1] == '\n') continue;
                normalized += definition[n];
            }
            definition = normalized;
        }
        SerializationJson signature = {
            {"source",ode::detail::sha256(definition)},
            {"result",language::typeName(fn->result)},
            {"schema",serializationSchema(fn->resultSchema,0,span)},
            {"parameters",SerializationJson::array()}
        };
        for (const auto& parameter : fn->parameters)
            signature["parameters"].push_back({language::typeName(parameter.type),serializationSchema(parameter.schema,0,span)});
        return signature;
    }

    std::string serializationClass(const std::shared_ptr<const language::ObjectClass>& type,
                                   SerializationBudget& budget, SourceSpan span, std::size_t depth = 0) {
        if (!type) fail("R2890","The value has no checked class identity.",span);
        if (const auto known = budget.classes.find(type.get()); known != budget.classes.end()) return known->second;
        if (depth > 32 || budget.classes.size() >= 512)
            fail("R2890","The class hierarchy exceeds the serialization budget.",span);
        tick(span);
        SerializationJson identity = {{"name",type->name},{"abstract",type->isAbstract},
            {"interface",type->isInterface},{"final",type->isFinal}};
        if (type->base) identity["base"] = serializationClass(type->base,budget,span,depth+1);
        // Do not store source, paths, callable bodies, or a registry lookup key in the file.
        for (const auto& contract : type->interfaces)
            identity["interfaces"][contract->name] = serializationClass(contract,budget,span,depth+1);
        for (const auto& [name,field] : type->fields)
            identity["fields"][name] = {language::typeName(field.member.type),static_cast<int>(field.access),
                                      serializationSchema(field.member.schema,0,span)};
        for (const auto& [name,method] : type->methods)
            identity["methods"][name] = {static_cast<int>(method.access),method.isStatic,method.isVirtual,
                method.isAbstract,method.isFinal,serializationMethod(method.function,span)};
        if (type->constructor) identity["constructor"] = serializationMethod(type->constructor,span);
        return budget.classes.emplace(type.get(),ode::detail::sha256(identity.dump())).first->second;
    }

    void serializationAlgebraBudget(const UniversalDefinition& definition, SerializationBudget& budget, SourceSpan span) {
        if (!definition) fail("R2890","An algebra value requires its immutable definition.",span);
        serializationCharge(budget.text,definition->json().size(),span);
        serializationCharge(budget.text,definition->sourceJson().size(),span);
    }

    SerializationJson encodeSerializationLeaf(const Value& value, SerializationBudget& budget, SourceSpan span) {
        const auto type = valueType(value);
        if (!serializableLeaf(type)) fail("R2890","The value is not supported by the data serialization codec.",span);
        std::optional<double> gamma;
        if (const auto* x = std::get_if<std::string>(&value)) serializationCharge(budget.text,x->size(),span);
        else if (const auto* x = std::get_if<P>(&value)) gamma = x->context().gamma();
        else if (const auto* x = std::get_if<MatrixValue>(&value)) {
            const auto width = (*x)->pentarnion ? 5u : 1u;
            serializationCharge(budget.coordinates,(*x)->values.size()*width,span);
            if ((*x)->pentarnion) gamma = (*x)->values.empty() ? context_.gamma() : (*x)->values.front().context().gamma();
        } else if (const auto* x = std::get_if<UniversalDefinition>(&value)) {
            serializationAlgebraBudget(*x,budget,span);
        } else if (const auto* x = std::get_if<UniversalElement>(&value)) {
            serializationAlgebraBudget(x->definition(),budget,span);
            serializationCharge(budget.coordinates,x->coefficients().size(),span);
        } else if (const auto* x = std::get_if<UniversalMatrix>(&value)) {
            serializationAlgebraBudget((*x)->algebra,budget,span);
            serializationCharge(budget.coordinates,(*x)->values.size(),span);
        } else if (const auto* x = std::get_if<TensorValue>(&value)) {
            if (!serializableTensorEntry((*x)->entryType)) fail("R2890","This tensor entry type is not serializable.",span);
            if ((*x)->algebra) serializationAlgebraBudget((*x)->algebra,budget,span);
            serializationCharge(budget.coordinates,(*x)->values.size(),span);
        }
        auto encoded = encodeWorkspaceValue(value,span);
        if (gamma) encoded["gamma"] = *gamma;
        return encoded;
    }

    SerializationJson encodeSerializationSequence(const Value& value, SerializationBudget& budget,
                                                  SourceSpan span, std::size_t depth) {
        const auto sequence = dsReadSequence(value,span);
        SerializationJson items = SerializationJson::array();
        for (I i = 0; i < sequence.size; ++i) {
            const auto item = dsSequenceCell(sequence,i,span,false);
            if (sequence.kind == "priority_queue") {
                const auto& data = dsRecord(item,span);
                items.push_back({{"value",encodeSerializationEntry(dsField(data,"value",span),budget,span,depth+1)},
                                 {"priority",real(dsField(data,"priority",span),span)},
                                 {"order",dsInteger(dsField(data,"order",span),span)}});
            } else items.push_back(encodeSerializationEntry(item,budget,span,depth+1));
        }
        return {{"type","sequence"},{"kind",sequence.kind},{"capacity",sequence.cap},
                {"sample",encodeSerializationEntry(sequence.fields.at("sample"),budget,span,depth+1)},
                {"serial",sequence.serial},{"value",std::move(items)}};
    }

    SerializationJson encodeSerializationEntry(const Value& value, SerializationBudget& budget,
                                               SourceSpan span, std::size_t depth) {
        serializationNode(budget,depth,span);
        if (const auto* tuple = std::get_if<TupleValue>(&value)) {
            auto items = SerializationJson::array();
            for (const auto& item : (*tuple)->values)
                items.push_back(encodeSerializationEntry(item,budget,span,depth+1));
            return {{"type","tuple"},{"value",std::move(items)}};
        }
        if (const auto* record = std::get_if<RecordValue>(&value)) {
            const auto& data = **record;
            if (data.objectTypeName || data.errorValue || data.extensionNamespace || data.movie ||
                bool(data.objectClass) != bool(data.objectFields))
                fail("R2890","This runtime record is not a serializable data value.",span);
            const auto format = structureFormat(data.fields);
            if (format == "PentaCore/sequence") return encodeSerializationSequence(value,budget,span,depth);
            if (!format.empty()) fail("R2890","This structured collection is not serializable.",span);
            auto fields = SerializationJson::object();
            for (const auto& [name,item] : data.objectFields ? *data.objectFields : data.fields) {
                serializationCharge(budget.text,name.size(),span);
                fields[name] = encodeSerializationEntry(item,budget,span,depth+1);
            }
            if (data.objectFields)
                return {{"type","object"},{"class",data.objectClass->name},
                        {"identity",serializationClass(data.objectClass,budget,span)},{"value",std::move(fields)}};
            return {{"type","record"},{"value",std::move(fields)}};
        }
        return encodeSerializationLeaf(value,budget,span);
    }

    nlohmann::json encodeSerializableValue(const Value& value, SourceSpan span) {
        SerializationBudget budget;
        try {
            return encodeSerializationEntry(value,budget,span,0);
        } catch (const Failure& error) {
            if (error.code == "R2890" || exceptionControlFailure(error.code)) throw;
            fail("R2890",error.what(),span);
        }
    }

    void matchSerializationAlgebra(const SerializationJson& snapshot, const UniversalDefinition& definition,
                                   SerializationBudget& budget, SourceSpan span) {
        serializationAlgebraBudget(definition,budget,span);
        if (snapshot != encodeWorkspaceAlgebra(definition,span))
            fail("R2890","The serialized algebra differs from the trusted prototype definition.",span);
    }

    std::vector<double> decodeSerializationCoordinates(const SerializationJson& data, std::size_t count,
                                                       SerializationBudget& budget, SourceSpan span) {
        if (!data.is_array() || data.size() != count)
            fail("R2890","Serialized coordinates differ from the checked shape.",span);
        serializationCharge(budget.coordinates,count,span);
        std::vector<double> coordinates;
        coordinates.reserve(count);
        for (const auto& number : data) {
            tick(span);
            coordinates.push_back(serializationReal(number,span));
        }
        return coordinates;
    }

    Value decodeSerializationTensor(const SerializationJson& entry, const TensorValue& prototype,
                                    SerializationBudget& budget, SourceSpan span) {
        const auto type = prototype->entryType;
        if (!serializableTensorEntry(type)) fail("R2890","This tensor entry type is not serializable.",span);
        if (type == Type::Element) {
            serializationKeys(entry,{"type","value","shape","entry_type","gamma","definition"},span);
            matchSerializationAlgebra(entry.at("definition"),prototype->algebra,budget,span);
        } else serializationKeys(entry,{"type","value","shape","entry_type","gamma"},span);
        const auto& shape = entry.at("shape");
        const auto gamma = serializationReal(entry.at("gamma"),span);
        if (serializationText(entry.at("entry_type"),span) != language::typeName(type) ||
            gamma != prototype->gamma || !shape.is_array() || shape.size() != prototype->shape.size())
            fail("R2890","The tensor descriptor differs from the trusted prototype.",span);
        for (std::size_t n = 0; n < shape.size(); ++n)
            if (savedSize(shape[n],span) != prototype->shape[n])
                fail("R2890","The tensor shape differs from the trusted prototype.",span);
        auto coordinates = decodeSerializationCoordinates(entry.at("value"),prototype->values.size(),budget,span);
        return tensorValue(type,prototype->algebra,gamma,prototype->shape,std::move(coordinates),span);
    }

    void matchSerializationGamma(const SerializationJson& entry, double expected, SourceSpan span) {
        const auto gamma = serializationReal(entry.at("gamma"),span);
        if (gamma != expected || gamma != context_.gamma())
            fail("R2890","The saved Pentarnion gamma differs from the prototype or active algebra context.",span);
    }

    Value decodeSerializationLeaf(const SerializationJson& entry, const Value& prototype,
                                  SerializationBudget& budget, SourceSpan span) {
        const auto type = valueType(prototype);
        if (!serializableLeaf(type)) fail("R2890","This prototype type is not serializable.",span);
        if (serializationText(entry.at("type"),span) != language::typeName(type))
            fail("R2890","The serialized type differs from the trusted prototype.",span);
        if (const auto* tensor = std::get_if<TensorValue>(&prototype))
            return decodeSerializationTensor(entry,*tensor,budget,span);

        const auto& data = entry.at("value");
        if (const auto* algebra = std::get_if<UniversalDefinition>(&prototype)) {
            serializationKeys(entry,{"type","value"},span);
            matchSerializationAlgebra(data,*algebra,budget,span);
            return *algebra;
        }
        if (const auto* element = std::get_if<UniversalElement>(&prototype)) {
            serializationKeys(entry,{"type","value","definition"},span);
            const auto definition = element->definition();
            matchSerializationAlgebra(entry.at("definition"),definition,budget,span);
            return UniversalElement(definition,decodeSerializationCoordinates(data,definition->dimension(),budget,span));
        }
        if (const auto* model = std::get_if<UniversalMatrix>(&prototype)) {
            serializationKeys(entry,{"type","value","definition","rows","columns","fixed_shape"},span);
            const auto definition = (*model)->algebra;
            matchSerializationAlgebra(entry.at("definition"),definition,budget,span);
            const auto rows = savedSize(entry.at("rows"),span), columns = savedSize(entry.at("columns"),span);
            const auto fixed = savedFixedArrayShape(entry,rows,columns,span);
            if (fixed != (*model)->fixedShape)
                fail("R2890","The fixed array shape differs from the trusted prototype.",span);
            const auto width = definition->dimension();
            if (rows > 1000000 || columns > 1000000 || (rows && columns > budget.coordinates / width / rows))
                fail("R2890","The serialized algebra array exceeds its coordinate budget.",span);
            auto coordinates = decodeSerializationCoordinates(data,rows*columns*width,budget,span);
            auto matrix = newUniversalMatrix(definition,rows,columns,span);
            matrix->values = std::move(coordinates);
            matrix->fixedShape = fixed;
            return UniversalMatrix(matrix);
        }
        if (const auto* model = std::get_if<MatrixValue>(&prototype)) {
            if ((*model)->pentarnion) {
                if ((*model)->fixedShape.empty()) serializationKeys(entry,{"type","value","rows","columns","gamma"},span);
                else serializationKeys(entry,{"type","value","rows","columns","gamma","fixed_shape"},span);
                matchSerializationGamma(entry,(*model)->values.empty() ? context_.gamma() : (*model)->values.front().context().gamma(),span);
            } else {
                if ((*model)->fixedShape.empty()) serializationKeys(entry,{"type","value","rows","columns"},span);
                else serializationKeys(entry,{"type","value","rows","columns","fixed_shape"},span);
            }
            const auto rows = savedSize(entry.at("rows"),span), columns = savedSize(entry.at("columns"),span);
            const auto fixed = savedFixedArrayShape(entry,rows,columns,span);
            if (fixed != (*model)->fixedShape)
                fail("R2890","The fixed array shape differs from the trusted prototype.",span);
            const auto width = (*model)->pentarnion ? 5u : 1u;
            if (!data.is_array() || rows > 1000000 || columns > 1000000 ||
                (rows && columns > budget.coordinates / width / rows) || data.size() != rows*columns)
                fail("R2890","The serialized matrix has invalid dimensions or exceeds its coordinate budget.",span);
            serializationCharge(budget.coordinates,data.size()*width,span);
        } else if (const auto* pentarnion = std::get_if<P>(&prototype)) {
            serializationKeys(entry,{"type","value","gamma"},span);
            matchSerializationGamma(entry,pentarnion->context().gamma(),span);
        } else {
            serializationKeys(entry,{"type","value"},span);
            if (type == Type::String) serializationCharge(budget.text,serializationText(data,span).size(),span);
        }
        // This branch has an explicit scalar/matrix allowlist. Workspace
        // callbacks, solution metadata, and constructor paths are unreachable.
        return decodeWorkspaceValue(entry,span);
    }

    Value decodeSerializationSequence(const SerializationJson& entry, const Value& prototype,
                                      SerializationBudget& budget, SourceSpan span, std::size_t depth) {
        serializationKeys(entry,{"type","kind","capacity","sample","serial","value"},span);
        if (serializationText(entry.at("type"),span) != "sequence")
            fail("R2890","The serialized value is not a sequence.",span);
        const auto model = dsReadSequence(prototype,span);
        if (serializationText(entry.at("kind"),span) != model.kind)
            fail("R2890","The serialized sequence kind differs from the trusted prototype.",span);
        const I capacity = savedInteger(entry.at("capacity"),span);
        const I serial = savedInteger(entry.at("serial"),span);
        const auto& data = entry.at("value");
        const bool heap = model.kind == "priority_queue";
        if (capacity < 1 || capacity > DsLimit || !data.is_array() || data.size() > static_cast<std::size_t>(capacity) ||
            (model.kind == "array" && (capacity != model.cap || data.size() != static_cast<std::size_t>(capacity))) ||
            serial < 0 || (!heap && serial != 0))
            fail("R2890","The serialized sequence has invalid size, capacity, or insertion order.",span);
        const auto& modelSample = model.fields.at("sample");
        auto sample = decodeSerializationEntry(entry.at("sample"),modelSample,{},budget,span,depth+1);
        if (model.kind == "bytes") dsCheckByte(sample,span);
        std::vector<Value> entries;
        entries.reserve(data.size());
        std::unordered_set<I> orders;
        for (const auto& item : data) {
            if (heap) {
                serializationKeys(item,{"value","priority","order"},span);
                const auto order = savedInteger(item.at("order"),span);
                if (order < 0 || order >= serial || !orders.insert(order).second)
                    fail("R2890","The serialized priority queue has invalid insertion order.",span);
                auto value = decodeSerializationEntry(item.at("value"),modelSample,{},budget,span,depth+1);
                entries.push_back(makeRecord({{"value",std::move(value)},{"order",order},
                    {"priority",serializationReal(item.at("priority"),span)}},span));
                const auto n = entries.size()-1;
                if (n && dsPriorityBefore(entries[n],entries[(n-1)/2],span))
                    fail("R2890","The serialized priority queue has an invalid heap order.",span);
            } else {
                auto value = decodeSerializationEntry(item,modelSample,{},budget,span,depth+1);
                if (model.kind == "bytes") dsCheckByte(value,span);
                entries.push_back(std::move(value));
            }
        }
        auto sequence = dsNewSequence(model.kind,std::move(sample),capacity,entries,span);
        if (!heap) return sequence;
        auto fields = dsRecord(sequence,span);
        fields.at("serial") = serial;
        return makeRecord(std::move(fields),span);
    }

    Value decodeSerializationRecord(const SerializationJson& entry, const Value& prototype,
                                    const std::shared_ptr<const language::ValueSchema>& expected,
                                    SerializationBudget& budget, SourceSpan span, std::size_t depth) {
        const auto& model = *std::get<RecordValue>(prototype);
        if (model.objectTypeName || model.errorValue || model.extensionNamespace || model.movie ||
            bool(model.objectClass) != bool(model.objectFields))
            fail("R2890","This runtime record is not a serialization prototype.",span);
        const auto format = structureFormat(model.fields);
        if (format == "PentaCore/sequence") return decodeSerializationSequence(entry,prototype,budget,span,depth);
        if (!format.empty()) fail("R2890","This structured collection is not deserializable.",span);
        const bool object = bool(model.objectFields);
        const auto& prototypeFields = object ? *model.objectFields : model.fields;
        if (object) {
            serializationKeys(entry,{"type","class","identity","value"},span);
            if (serializationText(entry.at("type"),span) != "object" ||
                serializationText(entry.at("class"),span) != model.objectClass->name ||
                serializationText(entry.at("identity"),span) != serializationClass(model.objectClass,budget,span))
                fail("R2890","The saved class identity differs from the trusted prototype.",span);
            if (expected && expected->objectValue &&
                !language::objectIsA(model.objectClass,expected->objectClass.lock()))
                fail("R2890","The saved object is incompatible with its checked class or interface.",span);
        } else {
            serializationKeys(entry,{"type","value"},span);
            if (serializationText(entry.at("type"),span) != "record")
                fail("R2890","The serialized value is not a data record.",span);
        }
        const auto& data = entry.at("value");
        if (!data.is_object() || data.size() != prototypeFields.size())
            fail("R2890","The serialized fields differ from the trusted prototype.",span);
        std::map<std::string,Value> fields;
        for (const auto& [name,value] : prototypeFields) {
            serializationCharge(budget.text,name.size(),span);
            if (!data.contains(name)) fail("R2890","A checked serialized field is missing.",span);
            std::shared_ptr<const language::ValueSchema> fieldSchema;
            if (object) {
                const auto field = language::objectField(model.objectClass,name).second;
                if (!field || field->member.type != valueType(value))
                    fail("R2890","The prototype has incompatible checked class fields.",span);
                fieldSchema = field->member.schema;
            } else if (expected) {
                for (const auto& field : expected->fields)
                    if (field.name == name) { fieldSchema = field.schema; break; }
            }
            fields.emplace(name,decodeSerializationEntry(data.at(name),value,fieldSchema,budget,span,depth+1));
        }
        if (object) {
            auto result = std::make_shared<RecordData>();
            result->objectClass = model.objectClass;
            result->objectView = model.objectView;
            result->objectFields = std::make_shared<const std::map<std::string,Value>>(std::move(fields));
            return RecordValue(std::move(result));
        }
        if (!structureFormat(fields).empty())
            fail("R2890","The serialized data cannot introduce internal collection identifiers.",span);
        return makeRecord(std::move(fields),span);
    }

    Value decodeSerializationEntry(const SerializationJson& entry, const Value& prototype,
                                   const std::shared_ptr<const language::ValueSchema>& expected,
                                   SerializationBudget& budget, SourceSpan span, std::size_t depth) {
        serializationNode(budget,depth,span);
        if (std::holds_alternative<RecordValue>(prototype))
            return decodeSerializationRecord(entry,prototype,expected,budget,span,depth);
        if (const auto* tuple = std::get_if<TupleValue>(&prototype)) {
            serializationKeys(entry,{"type","value"},span);
            const auto& data = entry.at("value");
            const auto& models = (*tuple)->values;
            if (serializationText(entry.at("type"),span) != "tuple" || !data.is_array() || data.size() != models.size())
                fail("R2890","The serialized tuple differs from the trusted prototype.",span);
            std::vector<Value> items;
            items.reserve(data.size());
            for (std::size_t n = 0; n < data.size(); ++n) {
                auto schema = expected && n < expected->elements.size() ? expected->elements[n].schema : nullptr;
                items.push_back(decodeSerializationEntry(data[n],models[n],schema,budget,span,depth+1));
            }
            return makeTuple(std::move(items),span);
        }
        return decodeSerializationLeaf(entry,prototype,budget,span);
    }

    Value decodeSerializableValue(const nlohmann::json& payload, const Value& prototype,
                                  const std::shared_ptr<const language::ValueSchema>& expected, SourceSpan span) {
        SerializationBudget budget;
        try {
            return decodeSerializationEntry(payload,prototype,expected,budget,span,0);
        } catch (const Failure& error) {
            if (error.code == "R2890" || exceptionControlFailure(error.code)) throw;
            fail("R2890",error.what(),span);
        }
    }
