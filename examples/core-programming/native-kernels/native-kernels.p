% Studio compiles the whole body as a serial kernel when first called.
native function pentarnion bracket_gap(pentarnion state, pentarnion factor) {
    return (factor*state)*state - factor*(state*state);
}

native function real gap_energy(pentarnionmatrix states, pentarnion factor) {
    real energy = 0.0;
    for (sample_index = 1:numel(states)) {
        pentarnion gap = bracket_gap(states(sample_index), factor);
        energy = energy + norm2(gap);
    }
    return energy;
}

native function real selected_total(matrix samples) {
    record settings = options(threshold=1.0, scale=2.0);
    record samples_kept = sequence("list", 0.0, 128);
    for (sample_index = 1:numel(samples)) {
        if (samples(sample_index) <= settings.threshold) { continue; }
        samples_kept = seq_push(samples_kept, samples(sample_index));
        if (seq_size(samples_kept) >= 128) { break; }
    }
    record snapshot = samples_kept;
    real total = 0.0;
    while (seq_size(samples_kept)>0) {
        total = total + settings.scale*seq_get(samples_kept, seq_size(samples_kept));
        samples_kept = seq_pop(samples_kept);
    }
    return total + 0.0*seq_size(snapshot);
}

native function matrix<2,3> prefix_rows(matrix<2,3> samples) {
    for (column_index=2:3) {
        for (row_index=1:2) {
            samples(row_index,column_index) = samples(row_index,column_index-1) + samples(row_index,column_index);
        }
    }
    return samples;
}

pentarnionmatrix states=[i,j+k;ell,i-j];
pentarnion factor=1+i;
real interpreted=0.0;
for (sample_index=1:numel(states)) {
    pentarnion state=states(sample_index);
    interpreted=interpreted+norm2((factor*state)*state-factor*(state*state));
}
assert(abs(gap_energy(states,factor)-interpreted)<1e-10);
assert(selected_total([0,1,2;3,4,-2])==18.0);
assert(selected_total(ones(1,256))==0.0);
matrix source_matrix=[1,2,3;4,5,6];
matrix prefixes=prefix_rows(source_matrix);
assert(prefixes(1,3)==6 && prefixes(2,3)==15 && source_matrix(2,3)==6);
display("Serial native kernels verified");
