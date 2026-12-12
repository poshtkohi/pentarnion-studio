% These three measurements share a reference larger than binary64 can resolve.
bigint reference=bigint("1267650600228229401496703205376");
tensor<bigint,3,2> trials=tensor(reference,[3,2]);
trials(2,1)=reference+1;
trials(3,1)=reference+5;
trials(2,2)=reference-1;
trials(3,2)=reference-5;
tensor<rational,2> third_moment=tensor_moment(trials,3,1);
tensor<rational,2> fourth_moment=tensor_moment(trials,4,1);
assert(third_moment(1)==6 && third_moment(2)==-6);
assert(fourth_moment(1)==rational("98/3") && fourth_moment(2)==fourth_moment(1));
mathdisplay(third_moment(1));
mathdisplay(third_moment(2));
mathdisplay(fourth_moment(1));
