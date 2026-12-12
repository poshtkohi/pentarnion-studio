#include "core_sequence_helpers.inc"
#include "core_keyed_helpers.inc"

    bool dsBoolean(const Value& value,SourceSpan span) const {
        if(const auto* item=std::get_if<BooleanValue>(&value))return item->value;
        fail("R2790","Expected a Boolean.",span);
    }
    std::uint32_t dsWord(const Value& storage,I at,SourceSpan span) const {
        const auto number=dsInteger(dsCell(storage,at,span),span);
        if(number<0||number>std::numeric_limits<std::uint32_t>::max())fail("R2790","Invalid bitset word.",span);
        return static_cast<std::uint32_t>(number);
    }
    Value dsBitsetOperation(const std::string& name,const std::vector<Value>& a,SourceSpan span) {
        constexpr auto format="PentaCore/bitset";
        if(name=="bitset_new"){
            const auto size=dsInteger(a[0],span);
            if(size<0||size>32*DsLimit)fail("R2790","Bitset size must be in 0..524288.",span);
            return makeRecord({{"format",std::string(format)},{"bit_count",size},
                {"_storage",dsPacked(std::vector<Value>(static_cast<std::size_t>((size+31)/32),I(0)),span)}},span);
        }
        const auto& base=dsExpect(a[0],format,span);
        const auto size=dsInteger(dsField(base,"bit_count",span),span);
        if(size<0||size>32*DsLimit)fail("R2790","Invalid bitset size.",span);
        const auto n=(size+31)/32;
        const auto& storage=dsField(base,"_storage",span);
        if(name=="bitset_count"){
            I count=0;
            for(I j=0;j<n;++j){tick(span);count+=std::popcount(dsWord(storage,j,span));}
            return count;
        }
        if(name=="bitset_combine"){
            const auto& other=dsExpect(a[1],format,span);
            if(dsInteger(dsField(other,"bit_count",span),span)!=size)fail("R2790","Bitsets must have equal lengths.",span);
            const auto& right=dsField(other,"_storage",span);const auto& op=dsText(a[2],span);
            if(op!="union"&&op!="intersection"&&op!="difference"&&op!="xor")
                fail("R2790","Use union, intersection, difference or xor.",span);
            std::vector<Value> words;
            words.reserve(static_cast<std::size_t>(n));
            for(I j=0;j<n;++j){
                tick(span);const auto x=dsWord(storage,j,span),y=dsWord(right,j,span);
                words.emplace_back(I(op=="union"?(x|y):op=="intersection"?(x&y):op=="difference"?(x&~y):(x^y)));
            }
            auto result=base;
            result.at("_storage")=dsPacked(words,span);
            return makeRecord(std::move(result),span);
        }
        const auto index=dsInteger(a[1],span);
        if(index<1||index>size)fail("R2790","Bit position must be in 1..bit_count.",span);
        const I at=(index-1)/32;
        const auto mask=std::uint32_t(1)<<((index-1)%32), word=dsWord(storage,at,span);
        if(name=="bitset_get")return BooleanValue{(word&mask)!=0};
        auto result=base;
        result.at("_storage")=dsStore(storage,at,Value(I(dsBoolean(a[2],span)?word|mask:word&~mask)),span);
        return makeRecord(std::move(result),span);
    }
    Value dsNamedOperation(const std::string& name,const std::vector<Value>& a,SourceSpan span) {
        constexpr auto structure="PentaCore/struct",structureSchema="PentaCore/struct-schema";
        constexpr auto variant="PentaCore/variant",variantSchema="PentaCore/variant-schema";
        constexpr auto enumeration="PentaCore/enum",enumSchema="PentaCore/enum-schema";
        if(name=="struct_schema"||name=="variant_schema"||name=="enum_schema"){
            const auto& label=dsText(a[0],span);
            if(label.empty()||label.size()>128)fail("R2790","Use a nonempty type name of at most 128 bytes.",span);
            const auto& prototype=dsRecord(a[1],span);
            if(prototype.empty())fail("R2790","A schema needs at least one field or case.",span);
            const auto* format=name=="struct_schema"?structureSchema:name=="variant_schema"?variantSchema:enumSchema;
            return makeRecord({{"format",std::string(format)},{"type_name",label},
                {name=="struct_schema"?"prototype":"cases",a[1]}},span);
        }
        if(name=="struct_new"){
            const auto& schema=dsExpect(a[0],structureSchema,span);
            const auto& prototype=dsField(schema,"prototype",span);
            dsMatch(prototype,a[1],span);
            std::optional<std::map<std::string,Value>> data;
            for(const auto& [name,model]:dsRecord(prototype,span)){
                const auto* field=std::get_if<RecordValue>(&model);
                if(!field||!(*field)->objectFields)continue;
                if(!data)data=dsRecord(a[1],span);
                data->at(name)=convert(data->at(name),Type::Record,span,runtimeSchema(model));
            }
            auto contents=data?makeRecord(std::move(*data),span):a[1];
            return makeRecord({{"format",std::string(structure)},{"type_name",dsField(schema,"type_name",span)},{"value",std::move(contents)}},span);
        }
        if(name=="struct_set"){
            auto result=dsExpect(a[0],structure,span);
            auto data=dsRecord(dsField(result,"value",span),span);
            for(const auto& [field,value]:dsRecord(a[1],span)){
                tick(span);data.at(field)=dsTypedValue(dsField(data,field,span),value,span);
            }
            result.at("value")=makeRecord(std::move(data),span);
            return makeRecord(std::move(result),span);
        }
        if(name=="variant_new"||name=="enum_value"){
            const bool isEnum=name=="enum_value";
            const auto& schema=dsExpect(a[0],isEnum?enumSchema:variantSchema,span);
            const auto& cases=dsField(schema,"cases",span);
            const auto& tag=dsText(a[1],span);
            const auto& model=dsField(dsRecord(cases,span),tag,span);
            auto value=isEnum?Value(I(0)):dsTypedValue(model,a[2],span);
            return makeRecord({{"format",std::string(isEnum?enumeration:variant)},
                {"type_name",dsField(schema,"type_name",span)},{"tag",tag},{"cases",cases},
                {"_storage",std::move(value)}},span);
        }
        const auto& data=dsExpect(a[0],name=="enum_label"?enumeration:variant,span);
        const auto& tag=dsField(data,"tag",span);
        if(name=="variant_get"){
            if(dsText(tag,span)!=dsText(a[1],span))fail("R2790","The requested variant case is inactive.",span);
            return dsField(data,"_storage",span);
        }
        return tag;
    }
    std::optional<Value> coreStructureCall(const Expr& expression,const std::vector<Value>& a) {
        const auto& name=expression.text;const auto span=expression.span;
        if(!language::coreStructureBuiltin(name))return {};
        if(name=="sequence"||name.starts_with("seq_")||name.starts_with("bytes_"))return dsSequenceOperation(name,a,span);
        if(name=="keyed"||name.starts_with("keyed_")||name=="set_combine")return dsKeyedOperation(name,a,span);
        if(name.starts_with("bitset_"))return dsBitsetOperation(name,a,span);
        if(name.starts_with("struct_")||name.starts_with("variant_")||name.starts_with("enum_"))return dsNamedOperation(name,a,span);
        constexpr auto option="PentaCore/option", result="PentaCore/result";
        if(name=="option_some"||name=="option_none"){
            const bool has=name=="option_some";
            return makeRecord({{"format",std::string(option)},{"has",BooleanValue{has}},
                               {"sample",a[0]},{"_storage",has?a[0]:Value(I(0))}},span);
        }
        if(name=="option_has"||name=="option_get"){
            const auto& data=dsExpect(a[0],option,span);
            const auto& has=dsField(data,"has",span);
            if(name=="option_has")return has;
            if(!dsBoolean(has,span))fail("R2790","The option is empty.",span);
            return dsField(data,"_storage",span);
        }
        if(name=="result_ok"||name=="result_error"){
            const bool success=name=="result_ok";
            return makeRecord({{"format",std::string(result)},{"success",BooleanValue{success}},
                               {"ok_sample",a[0]},{"error_sample",a[1]},{"_storage",a[success?0:1]}},span);
        }
        auto& data=dsExpect(a[0],result,span);
        const auto& success=dsField(data,"success",span);
        if(name=="result_is_ok")return success;
        if(dsBoolean(success,span)!=(name=="result_get"))fail("R2790","The requested result branch is inactive.",span);
        return dsField(data,"_storage",span);
    }
