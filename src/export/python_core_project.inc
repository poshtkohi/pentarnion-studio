R"PENTA_P(
# Value classes and data-only checkpoints for the checked project exporter.
from dataclasses import dataclass
from pathlib import Path
import json
import math
import os
import struct
import tempfile
import zlib

_CORE_MAX_FILE = 8 * 1024 * 1024
_core_root = None

@dataclass(frozen=True)
class _CoreObject:
    name: str
    identity: str
    names: tuple
    types: tuple
    values: tuple

@dataclass(frozen=True)
class _CoreList:
    sample: _CoreObject
    capacity: int
    values: tuple

def _core_path(value):
    path = Path(value)
    if not path.is_absolute():
        path = _core_root / path
    resolved = path.resolve()
    if not resolved.is_relative_to(_core_root):
        raise ValueError("Portable data paths must stay inside their export bundle")
    return resolved

def _core_read(path):
    with _core_path(path).open('rb') as file:
        data = file.read(_CORE_MAX_FILE + 1)
    if len(data) > _CORE_MAX_FILE:
        raise ValueError("Portable data file exceeds 8 MiB")
    return data

def _core_flag(value):
    if not np.isscalar(value) or value not in (False, True):
        raise ValueError("Use a boolean or 0/1")
    return bool(value)

def _core_write(path, data, overwrite=False):
    path = _core_path(path)
    if len(data) > _CORE_MAX_FILE:
        raise ValueError("Portable data file exceeds 8 MiB")
    if not path.parent.is_dir():
        raise ValueError("Create the output directory before writing")
    fd, name = tempfile.mkstemp(prefix=".penta-export-", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as file:
            file.write(data)
        if _core_flag(overwrite):
            os.replace(name, path)
        else:
            os.link(name, path)
    finally:
        Path(name).unlink(missing_ok=True)

def _core_get_field(value, name):
    if not isinstance(value, _CoreObject) or name not in value.names:
        raise ValueError("Unknown checked object field")
    return value.values[value.names.index(name)]

def _core_encode(value, kind="record", depth=0):
    if depth > 32:
        raise ValueError("Checkpoint nesting exceeds 32")
    if isinstance(value, _CoreObject):
        fields = {name: _core_encode(item, field_kind, depth+1)
                  for name, field_kind, item in zip(value.names, value.types, value.values)}
        return {"type": "object", "class": value.name, "identity": value.identity, "value": fields}
    if kind == "real" and np.isscalar(value) and not isinstance(value, (bool, np.bool_)):
        real = float(value)
        if math.isfinite(real):
            return {"type": "real", "value": real}
    if kind == "boolean":
        return {"type": "boolean", "value": _core_flag(value)}
    if kind == "string" and isinstance(value, str):
        return {"type": "string", "value": value}
    raise ValueError("Portable class checkpoints support finite real, boolean, string and object fields")

def _core_decode(data, prototype, kind="record", depth=0):
    if depth > 32 or not isinstance(data, dict):
        raise ValueError("Invalid portable checkpoint field")
    if isinstance(prototype, _CoreObject):
        if set(data) != {"type", "class", "identity", "value"} or data["type"] != "object":
            raise ValueError("Expected a typed object checkpoint")
        fields = data["value"]
        if (data["class"] != prototype.name or data["identity"] != prototype.identity
                or not isinstance(fields, dict) or set(fields) != set(prototype.names)):
            raise ValueError("Saved class identity or fields differ from the checked prototype")
        values = tuple(_core_decode(fields[name], leaf, leaf_kind, depth+1)
                       for name, leaf_kind, leaf in zip(prototype.names, prototype.types, prototype.values))
        return _CoreObject(prototype.name, prototype.identity, prototype.names, prototype.types, values)
    if set(data) != {"type", "value"} or data["type"] != kind:
        raise ValueError("Saved field type differs from the checked prototype")
    field = data["value"]
    if kind == "real" and type(field) in (int, float) and math.isfinite(field):
        return float(field)
    if kind == "boolean" and type(field) is bool:
        return field
    if kind == "string" and isinstance(field, str):
        return field
    raise ValueError("Invalid typed checkpoint scalar")

def _core_unique_json(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Duplicate checkpoint JSON key")
        result[key] = value
    return result

def _core_to_json(value, pretty=False):
    return json.dumps({"format": "PentarnionValue", "version": 1, "payload": _core_encode(value)},
                      indent=2 if _core_flag(pretty) else None, allow_nan=False, ensure_ascii=False)

def _core_from_json(text, prototype):
    if len(text.encode("utf-8")) > _CORE_MAX_FILE:
        raise ValueError("JSON checkpoint exceeds 8 MiB")
    data = json.loads(text, object_pairs_hook=_core_unique_json)
    if (not isinstance(data, dict) or set(data) != {"format", "version", "payload"}
            or data["format"] != "PentarnionValue" or type(data["version"]) is not int or data["version"] != 1):
        raise ValueError("Invalid PentarnionValue JSON envelope")
    return _core_decode(data["payload"], prototype)

def _core_cbor_head(major, n):
    if n < 24:
        return bytes([major*32 + n])
    if n <= 0xff:
        return bytes([major*32+24, n])
    if n <= 0xffff:
        return bytes([major*32+25]) + struct.pack(">H", n)
    return bytes([major*32+26]) + struct.pack(">I", n)

def _core_cbor_write(value):
    if type(value) is bool:
        return bytes([0xf5 if value else 0xf4])
    if type(value) is float:
        return b"\xfb" + struct.pack(">d",value)
    if isinstance(value, str):
        encoded = value.encode("utf-8")
        return _core_cbor_head(3,len(encoded)) + encoded
    if isinstance(value, dict):
        return _core_cbor_head(5,len(value)) + b"".join(_core_cbor_write(key)+_core_cbor_write(item)
                                                      for key,item in sorted(value.items()))
    raise ValueError("Invalid portable CBOR value")

def _core_cbor_read(payload):
    position = 0
    nodes = 0

    def take(count):
        nonlocal position
        if count > len(payload)-position:
            raise ValueError("Truncated CBOR checkpoint")
        data = payload[position:position+count]
        position += count
        return data

    def item(depth):
        nonlocal nodes
        nodes += 1
        if depth > 68 or nodes > 100000:
            raise ValueError("CBOR checkpoint budget exceeded")
        initial = take(1)[0]
        major, info = divmod(initial, 32)
        if major == 7:
            if info in (20,21):
                return info == 21
            if info in (25,26,27):
                return struct.unpack({25:">e",26:">f",27:">d"}[info],take(1 << (info-24)))[0]
            raise ValueError("Unsupported portable CBOR scalar")
        if info >= 28:
            raise ValueError("Unsupported portable CBOR length")
        size = info if info < 24 else int.from_bytes(take(1 << (info-24)), "big")
        if major == 0:
            return size
        if major == 1:
            return -size-1
        if major == 3:
            return take(size).decode("utf-8")
        if major == 5 and size <= 100000:
            result = {}
            for _ in range(size):
                key = item(depth+1)
                if not isinstance(key,str) or key in result:
                    raise ValueError("Invalid or duplicate CBOR map key")
                result[key] = item(depth+1)
            return result
        raise ValueError("Unsupported portable CBOR value")
    result = item(0)
    if position != len(payload):
        raise ValueError("Trailing bytes in CBOR checkpoint")
    return result

def _core_to_binary(value):
    payload = _core_cbor_write(_core_encode(value))
    return struct.pack("<8sHHQI", b"PENTAVAL", 1, 0, len(payload), zlib.crc32(payload)) + payload

def _core_from_binary(data, prototype):
    if len(data) < 24:
        raise ValueError("Truncated PentarnionValue binary envelope")
    magic, version, flags, size, crc = struct.unpack("<8sHHQI", data[:24])
    payload = data[24:]
    if magic != b"PENTAVAL" or version != 1 or flags or size != len(payload) or crc != zlib.crc32(payload):
        raise ValueError("Invalid PentarnionValue binary envelope")
    return _core_decode(_core_cbor_read(payload),prototype)

def _core_make_object(name, identity, base, names, types, values):
    own_names, own_types, own_values = tuple(names), tuple(types), tuple(values)
    if base is None:
        return _CoreObject(name, identity, own_names, own_types, own_values)
    return _CoreObject(name, identity, base.names+own_names, base.types+own_types, base.values+own_values)

def _core_format_real(value, style, precision):
    styles={"general":"g", "fixed":"f", "scientific":"e"}
    if not math.isfinite(value) or style not in styles or precision != int(precision) or not 0 <= precision <= 1000:
        raise ValueError("Portable real formatting needs a finite real and explicit precision 0..1000")
    return format(float(value), "."+str(int(precision))+styles[style])

class PentaScriptError(Exception):
    def __init__(self,payload):
        self.payload=payload
        super().__init__(payload['message'])

def _core_script_error(code,message):
    if (not code or "\0" in code or "\0" in message or
            code in {'R1005','R1006','R1009','R1010','R1999','R2703','R2740'}):
        raise ValueError("A script error needs nonempty code and NUL-free text. Control codes are reserved.")
    return {"code":code,"message":message}


def p_core(operation, *args):
    global _core_root
    if operation == 'root':
        _core_root = Path(args[0]).resolve().parent
    elif operation == 'make_error':
        return _core_script_error(*args)
    elif operation == 'error_field':
        return args[0][args[1]]
    elif operation == 'caught_error':
        return args[0].payload
    elif operation == 'make_object':
        return _core_make_object(*args)
    elif operation == 'get_field':
        return _core_get_field(*args)
    elif operation == 'set_field':
        original, name, value = args
        _core_get_field(original, name)
        index = original.names.index(name)
        values = original.values[:index]+(value,)+original.values[index+1:]
        return _CoreObject(original.name,original.identity,original.names,original.types,values)
    elif operation == 'dispatch':
        identities, functions, parameters = args
        try:
            index = identities.index(parameters[0].identity)
        except (AttributeError, ValueError):
            raise ValueError("Receiver has no checked implementation") from None
        return functions[index](*parameters)
    elif operation == 'sequence':
        _, sample, *settings = args
        capacity = int(settings[0]) if settings else 16384
        if not 1 <= capacity <= 16384:
            raise ValueError("List capacity must be in 1..16384")
        return _CoreList(sample,capacity,())
    elif operation == 'seq_push':
        seq, value=args
        if not isinstance(seq,_CoreList) or len(seq.values) >= seq.capacity:
            raise ValueError("Portable typed list capacity exceeded")
        return _CoreList(seq.sample,seq.capacity,seq.values+(value,))
    elif operation == 'seq_get':
        seq,index=args
        if not 1 <= index <= len(seq.values):
            raise IndexError("Portable typed list index out of bounds")
        return seq.values[int(index)-1]
    elif operation == 'seq_size':
        return len(args[0].values)
    elif operation == 'fs.project_root':
        return _core_root
    elif operation == 'fs.path':
        return Path(args[0])
    elif operation == 'path.join':
        return Path(args[0]).joinpath(*args[1:])
    elif operation == 'path.parent':
        return args[0].parent
    elif operation == 'path.text':
        return str(args[0])
    elif operation == 'path.name':
        return args[0].name
    elif operation == 'path.stem':
        return args[0].stem
    elif operation == 'path.extension':
        return args[0].suffix
    elif operation in ('fs.exists','fs.is_file','fs.is_directory'):
        path = _core_path(args[0])
        return {'fs.exists':path.exists,'fs.is_file':path.is_file,'fs.is_directory':path.is_dir}[operation]()
    elif operation == 'fs.create_directory':
        _core_path(args[0]).mkdir(parents=(_core_flag(args[1]) if len(args)>1 else True), exist_ok=True)
        return 0
    elif operation == 'fs.read_text':
        return _core_read(args[0]).decode("utf-8")
    elif operation == 'fs.write_text':
        _core_write(args[0],args[1].encode("utf-8"),*args[2:])
        return 0
    elif operation == 'serialize.save_json':
        _core_write(args[0],_core_to_json(args[1],True).encode("utf-8"),*args[2:])
        return 0
    elif operation == 'serialize.load_json':
        return _core_from_json(_core_read(args[0]).decode("utf-8"),args[1])
    elif operation == 'serialize.save_binary':
        _core_write(args[0],_core_to_binary(args[1]),*args[2:])
        return 0
    elif operation == 'serialize.load_binary':
        return _core_from_binary(_core_read(args[0]),args[1])
    elif operation == 'serialize.to_json':
        return _core_to_json(*args)
    elif operation == 'serialize.from_json':
        return _core_from_json(*args)
    elif operation == 'text.concat':
        return ''.join(args)
    elif operation == 'text.from_codepoint':
        cp=int(args[0])
        if not 0<=cp<=0x10ffff or 0xd800<=cp<=0xdfff:
            raise ValueError("Invalid Unicode scalar")
        return chr(cp)
    elif operation == 'text.format_real':
        return _core_format_real(*args)
    elif operation == 'text.format_integer':
        number, *base = args
        return _core_format_int(int(number),int(base[0]) if base else 10)
    else:
        raise ValueError("Unknown portable project operation: " + operation)

def _core_format_int(value, base):
    if not 2 <= base <= 36:
        raise ValueError("Integer base must be in 2..36")
    digits="0123456789abcdefghijklmnopqrstuvwxyz"
    remaining=abs(value)
    formatted=""
    while remaining:
        remaining,digit=divmod(remaining,base)
        formatted=digits[digit]+formatted
    return ("-" if value<0 else "")+(formatted or "0")
)PENTA_P"

