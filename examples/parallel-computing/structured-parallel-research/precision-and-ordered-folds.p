use_algebra("A_gamma",gamma=1);

function rational exact_fraction() {
    return rational("1/3")+rational("1/6");
}

function mpreal root_two(integer digits) {
    return sqrt(mpreal("2",digits));
}

taskgroup {
    future<rational> exact=spawn(@exact_fraction);
    future<mpreal> short_run=spawn(@root_two,40);
    future<mpreal> long_run=spawn(@root_two,100);
    rational half=await(exact);
    mpreal short_root=await(short_run);
    mpreal long_root=await(long_run);
    assert(half==rational("1/2"));
    assert(abs(long_root^2-mpreal("2",100))<mpreal("1e-90",100));
    display("An exact fraction and roots at two precisions",half,short_root,long_root);
}

function pentarnion basis_entry(integer ordinal) {
    if (ordinal==1) { return i; }
    if (ordinal==2) { return j; }
    return k;
}

function pentarnion combine_entries(pentarnion left,pentarnion right) {
    return left*right;
}

taskbatch<pentarnion> entries=parmap(@basis_entry,1:3);
pentarnion multiplicative_identity=1;
pentarnion folded=parfold(@combine_entries,entries,multiplicative_identity,options(mode="ordered"));
pentarnion tree=parfold(@combine_entries,entries,multiplicative_identity,options(mode="fixed_tree"));
assert(abs(norm2(folded-(i*j)*k))<1e-12);
assert(abs(norm2(tree-i*(j*k)))<1e-12);
display("Left fold and fixed-tree fold",folded,tree);
