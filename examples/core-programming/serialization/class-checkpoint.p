% A checkpoint stores typed data and restores it using the class already in scope.
class Reading {
    private real raw_value;
    constructor(real raw) : raw_value(raw) {}
    public virtual real value() { return this.raw_value; }
}

class CalibratedReading extends Reading {
    private real correction;
    constructor(real raw, real offset) : super(raw), correction(offset) {}
    public override real value() { return super.value() + this.correction; }
}

Reading sample = CalibratedReading(10.0, 0.25);
Reading exemplar = CalibratedReading(0.0, 0.0);
path output = fs.project_root().join("results", "serialization");
fs.create_directory(output);
path json_file = output.join("reading.json");
path binary_file = output.join("reading.pbin");

serialize.save_json(json_file, sample, true);
serialize.save_binary(binary_file, sample, true);

Reading from_json = serialize.load_json(json_file, exemplar);
Reading from_binary = serialize.load_binary(binary_file, exemplar);
assert(from_json.value() == 10.25);
assert(from_binary.value() == 10.25);
assert(exemplar.value() == 0.0);
display("Restored calibrated reading", from_binary.value());
