% A reading owns its timestamp and its calibrated value.
class Measurement {
    public real time;
    private real reading;

    constructor(real timestamp, real measured) : time(timestamp), reading(measured) {
        assert(timestamp >= 0.0);
    }

    public real magnitude() {
        return abs(this.reading);
    }

    public Measurement shifted(real offset) {
        this.reading = this.reading + offset;
        return this;
    }

    public static Measurement zero_reading(real timestamp) {
        return Measurement(timestamp, 0.0);
    }
}

% A value class can own other class values.
class SamplePair {
    private Measurement first_reading;
    private Measurement second_reading;

    constructor(Measurement first_sample, Measurement second_sample)
        : first_reading(first_sample), second_reading(second_sample) {}

    public real combined_magnitude() {
        return this.first_reading.magnitude() + this.second_reading.magnitude();
    }

    public SamplePair with_first(Measurement measured) {
        this.first_reading = measured;
        return this;
    }
}

Measurement original = Measurement(1.0, 2.5);
Measurement revised = original;
revised.time = 4.0;
revised = revised.shifted(1.25);

assert(original.time == 1.0);
assert(original.magnitude() == 2.5);
assert(revised.time == 4.0);
assert(revised.magnitude() == 3.75);
original.shifted(10.0);
assert(original.magnitude() == 2.5);

SamplePair pair = SamplePair(original, revised);
SamplePair recalibrated = pair.with_first(Measurement.zero_reading(0.0));
assert(pair.combined_magnitude() == 6.25);
assert(recalibrated.combined_magnitude() == 3.75);

record readings = sequence("list", original);
readings = seq_push(readings, original);
readings = seq_push(readings, revised);
Measurement stored = seq_get(readings, 1);
stored.time = 8.0;
assert(seq_get(readings, 1).time == 1.0);

display("Original and shifted magnitudes:", original.magnitude(), revised.magnitude());
display("Pair totals before and after recalibration:", pair.combined_magnitude(), recalibrated.combined_magnitude());
