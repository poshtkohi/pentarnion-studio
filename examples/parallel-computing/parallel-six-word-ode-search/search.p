% Six ordered Pentarnion vector fields, with a target of accepted models.
use_algebra("A_gamma",gamma=0.5);
clc;
clear;

% In chaos mode target_candidates counts chaotic models only.
% Set chaos_focus=false to look for periodic orbits on the recurrence-first grid.
boolean chaos_focus=true;
integer target_candidates=1000;
integer target_periodic_candidates=0;
% For a sweep, set both interval bounds and choose at least two gamma samples.
real gamma_min=0.5;
real gamma_max=1.0;
integer gamma_samples=5;
% Count distinct chaos cases. Use zero for either distance to disable that check.
real coefficient_family_radius=0.18;
integer candidates_per_word_and_family=2;
real trajectory_minimum_distance=0.04;
% Export verified variations as well as distinct candidates.
boolean save_similar_plots=true;
integer workers=64;
boolean async_groups=true;
integer coefficient_pairs_per_batch=12;
integer validation_batch_size=32;
integer initial_guesses_per_model=8;
integer first_pair=1;
% Zero uses the whole global catalogue. Local refinement has its own allowance.
integer global_pair_budget=0;
integer sparse_maximum=4;
integer validations_per_word=16;
integer local_pairs_per_batch=4;
integer local_neighborhoods=64;
integer local_candidates_per_neighborhood=2;
real local_neighborhood_radius=0.30;
real local_radius=0.18;
real screen_minimum=0.02;
real validation_minimum=0.04;
matrix chaos_horizons=[120,360];
integer chaos_max_steps=500000;
integer chaos_max_seconds=16;
% Both saved PNGs are compressed losslessly. Set their pixel dimensions here.
integer image_width=920;
integer image_height=620;
% Replay samples over the full validation interval for denser 3D trajectories.
integer trajectory_samples=48000;
% Use "auto" or choose x, y and z in order, e.g. "1,j,ell".
string trajectory_axes="i, j, k";
boolean show_lyapunov=true;
% Set shuffle_order=true for a seeded permutation of the same finite grid.
% A zero shuffle_seed chooses a fresh seed. Use the printed seed to replay.
boolean shuffle_order=false;
integer shuffle_seed=5987125;
matrix quadratic_strengths=[0.35,0.6,1,1.5,2.25,3];

assert(target_candidates>=1 && target_candidates<=1000000,"Choose a positive candidate target up to 1000000");
assert(target_periodic_candidates>=0 && target_periodic_candidates<=1000000,"Choose 0 to 1000000 periodic candidates");
assert(gamma_min>=0 && gamma_min<=gamma_max && gamma_max<=1,"Choose gamma bounds with 0 <= gamma_min <= gamma_max <= 1");
assert((gamma_samples==1 && gamma_min==gamma_max) || (gamma_samples>=2 && gamma_min<gamma_max),
    "For a fixed gamma use equal bounds and one sample. For an interval use increasing bounds and at least two samples");
assert(coefficient_family_radius>=0 && coefficient_family_radius<=2,"Choose a coefficient family radius from 0 to 2");
assert(candidates_per_word_and_family>=1,"Choose a positive quota per coefficient family and word");
assert(trajectory_minimum_distance>=0,"Choose a nonnegative trajectory distance");
assert(workers>=1 && workers<=64,"Choose 1 to 64 worker threads");
assert(validation_batch_size>=1 && validation_batch_size<=32,"Choose 1 to 32 validation trajectories per batch");
assert(initial_guesses_per_model>=1 && initial_guesses_per_model<=242,"Choose 1 to 242 initial directions");
assert(coefficient_pairs_per_batch>=1 && coefficient_pairs_per_batch*initial_guesses_per_model<=256,
    "Choose a batch with at most 256 coefficient-pair and initial-direction combinations");
assert(global_pair_budget>=0,"Choose a nonnegative global pair budget");
assert(sparse_maximum>=1 && sparse_maximum<=4,"Choose 1 to 4 nonzero coordinates for the sparse group");
assert(validations_per_word>=1 && validations_per_word<=256,"Choose 1 to 256 validation runs per word and batch");
assert(local_pairs_per_batch>=0 && local_pairs_per_batch*initial_guesses_per_model<=256,
    "Choose a local batch with at most 256 parameter and initial-direction combinations");
assert(local_neighborhoods>=1 && local_neighborhoods<=256,"Choose 1 to 256 local neighborhoods");
assert(local_candidates_per_neighborhood>=1,"Choose at least one saved local candidate per neighborhood");
assert(local_neighborhood_radius>0 && local_neighborhood_radius<=2,
    "Choose a relative neighborhood radius between 0 and 2");
assert(local_radius>0 && local_radius<1,"Choose a local perturbation radius between 0 and 1");
assert(screen_minimum>0 && validation_minimum>0,"Choose positive screen and validation thresholds");
assert(numel(chaos_horizons)==2 && chaos_horizons(1)>70 && chaos_horizons(2)>chaos_horizons(1) &&
    chaos_horizons(2)<=1800,"Choose two increasing chaos horizons between 70 and 1800");
assert(chaos_max_steps>=1 && chaos_max_steps<=100000000 && chaos_max_seconds>=1 && chaos_max_seconds<=240,
    "Choose positive per-replay step and time limits");
assert(shuffle_seed>=0,"Choose 0 or a positive shuffle_seed");
assert(image_width>=160 && image_width<=16000 && image_height>=120 && image_height<=16000,
    "Choose an image width of 160 to 16000 and a height of 120 to 16000 pixels");
assert(image_width*image_height<=16000000,"Each candidate image is limited to 16000000 pixels");
assert(trajectory_samples>=2 && trajectory_samples<=100000,"Choose 2 to 100000 trajectory samples");
record candidate_images=options(width=image_width,height=image_height,trajectory_samples=trajectory_samples,
    trajectory_projection=trajectory_axes,show_lyapunov=show_lyapunov);
assert(numel(quadratic_strengths)>=1 && numel(quadratic_strengths)<=64,"Choose 1 to 64 quadratic strengths");
real previous_strength=0;
for (s=1:numel(quadratic_strengths)) {
    assert(quadratic_strengths(s)>previous_strength,"Quadratic strengths must be positive and strictly increasing");
    previous_strength=quadratic_strengths(s);
}
parlimits(options(operations=100000000,admissions=65536));

ode word_bpp_right(t,pentarnion p;pentarnion A,pentarnion B) {
    p'=A*p+B*(p*p);
}

ode word_bpp_left(t,pentarnion p;pentarnion A,pentarnion B) {
    p'=A*p+(B*p)*p;
}

ode word_pbp_left(t,pentarnion p;pentarnion A,pentarnion B) {
    p'=A*p+(p*B)*p;
}

ode word_pbp_right(t,pentarnion p;pentarnion A,pentarnion B) {
    p'=A*p+p*(B*p);
}

ode word_ppb_left(t,pentarnion p;pentarnion A,pentarnion B) {
    p'=A*p+(p*p)*B;
}

ode word_ppb_right(t,pentarnion p;pentarnion A,pentarnion B) {
    p'=A*p+p*(p*B);
}

function real catalogue_gcd(real left,real right) {
    while (right>0) {
        real remainder=left-right*floor(left/right);
        left=right;
        right=remainder;
    }
    return left;
}

function integer sample_coprime_stride(integer domain_size) {
    integer stride=randi(domain_size-1);
    while (catalogue_gcd(stride,domain_size)!=1) {
        stride=randi(domain_size-1);
    }
    return stride;
}

function matrix coefficient_batch(matrix directions,matrix nonreal,matrix strengths,integer start,integer count,
    integer stride,integer offset) {
    real na=size(directions,1);
    real nb=size(nonreal,1);
    real total=na*nb*numel(strengths);
    matrix pairs=zeros(count,10);
    for (entry_index=1:count) {
        % The coprime modular step visits each catalogue entry exactly once.
        real raw=offset+stride*(start+entry_index-2);
        real key=raw-total*floor(raw/total);
        real strip=floor(key/na);
        real a=key-na*strip+1;
        real strength=floor(strip/nb);
        real b=strip-nb*strength+1;
        pairs(entry_index,:)=[directions(a,:),strengths(strength+1)*nonreal(b,:)];
    }
    return pairs;
}

function integer same_complex_direction(matrix imaginary_part,matrix axis_coefficients) {
    % Norm-scaled double-roundoff allowance for the rank-one test.
    real tolerance=7.2e-15*norm(imaginary_part)*norm(axis_coefficients);
    for (i0=1:3) {
        for (j0=i0+1:4) {
            real minor=imaginary_part(i0)*axis_coefficients(j0)-imaginary_part(j0)*axis_coefficients(i0);
            if (abs(minor)>tolerance) { return 0; }
        }
    }
    return 1;
}

function matrix complex_slice_starts(matrix pairs,matrix initials) {
    % Pure u satisfies u*u=-norm(u)^2. A, B and p0 in span(1,u)
    % give an autonomous complex Riccati equation for each word.
    integer n_initials=size(initials,1);
    matrix result=zeros(1,size(pairs,1)*n_initials);
    for (pair=1:size(pairs,1)) {
        matrix pure_a=pairs(pair,2:5);
        matrix anchor=pairs(pair,7:10);
        if (norm(anchor)==0) { anchor=pure_a; }
        if (same_complex_direction(pure_a,anchor)==0) { continue; }
        for (start=1:n_initials) {
            if (same_complex_direction(initials(start,2:5),anchor)==1) {
                result((pair-1)*n_initials+start)=1;
            }
        }
    }
    return result;
}

function integer chaos_active_count(matrix direction) {
    integer active=0;
    for (coordinate=1:size(direction,2)) {
        if (direction(1,coordinate)!=0) {
            active=active+1;
        }
    }
    return active;
}

function integer chaos_support_count(matrix directions,integer maximum_active) {
    integer count=0;
    for (row=1:size(directions,1)) {
        if (chaos_active_count(directions(row,:))<=maximum_active) {
            count=count+1;
        }
    }
    return count;
}

function matrix chaos_support_order(matrix directions,integer maximum_active) {
    integer sparse_count=chaos_support_count(directions,maximum_active);
    matrix ordered=zeros(size(directions,1),size(directions,2));
    integer sparse_row=1;
    integer broader_row=sparse_count+1;
    for (row=1:size(directions,1)) {
        if (chaos_active_count(directions(row,:))<=maximum_active) {
            ordered(sparse_row,:)=directions(row,:);
            sparse_row=sparse_row+1;
        } else {
            ordered(broader_row,:)=directions(row,:);
            broader_row=broader_row+1;
        }
    }
    return ordered;
}

function matrix chaos_weight_direction(matrix direction,real phase) {
    % Keep the signs and zeros. Rotating unequal weights sample different
    % coefficient ratios across the catalogue without increasing its size.
    matrix weighted=direction;
    for (coordinate=1:5) {
        real weight_key=phase+coordinate-1;
        weighted(1,coordinate)=direction(1,coordinate)*
            (0.6+0.2*(weight_key-5*floor(weight_key/5)));
    }
    return weighted/norm(weighted);
}

function matrix chaos_global_batch(matrix ordered_a,matrix ordered_b,matrix strengths,
    integer sparse_a,integer sparse_b,integer use_sparse,integer start,integer count,
    integer stride,integer offset,integer vary_magnitudes) {
    integer count_a=size(ordered_a,1);
    integer count_b=size(ordered_b,1);
    integer plane=sparse_a*sparse_b;
    if (use_sparse==0) {
        plane=count_a*count_b-plane;
    }
    integer total=plane*numel(strengths);
    matrix pairs=zeros(count,10);
    for (row=1:count) {
        real raw=offset+stride*(start+row-2);
        real key=raw-total*floor(raw/total);
        real strength_index=floor(key/plane)+1;
        real direction_key=key-plane*(strength_index-1);
        real a_index=0;
        real b_index=0;
        if (use_sparse==1) {
            b_index=floor(direction_key/sparse_a)+1;
            a_index=direction_key-sparse_a*(b_index-1)+1;
        } else {
            % The complement partitions into (broader A, any B) and
            % (sparse A, broader B). Its strata never repeat a sign pattern.
            integer broader_a=count_a-sparse_a;
            integer broader_plane=broader_a*count_b;
            if (direction_key<broader_plane) {
                b_index=floor(direction_key/broader_a)+1;
                a_index=sparse_a+direction_key-broader_a*(b_index-1)+1;
            } else {
                real remainder=direction_key-broader_plane;
                real b_offset=floor(remainder/sparse_a);
                a_index=remainder-sparse_a*b_offset+1;
                b_index=sparse_b+b_offset+1;
            }
        }
        matrix a=ordered_a(a_index,:);
        matrix b=ordered_b(b_index,:);
        if (vary_magnitudes==1) {
            % Retain equal-magnitude control rows at one sixth of logical
            % positions. The other rows carry one of five unequal patterns.
            real profile=key-6*floor(key/6);
            if (profile>0) {
                a=chaos_weight_direction(a,profile+a_index);
                b=chaos_weight_direction(b,2*profile+b_index);
            }
        }
        pairs(row,:)=[a,strengths(strength_index)*b];
    }
    return pairs;
}

function matrix chaos_local_batch(matrix center,integer count,real radius) {
    matrix pairs=zeros(count,10);
    matrix draws=rand(count,10);
    real norm_a=norm(center(1,1:5));
    real norm_b=norm(center(1,6:10));
    for (row=1:count) {
        matrix trial=center;
        for (coordinate=1:10) {
            trial(1,coordinate)=center(1,coordinate)*(1+radius*(2*draws(row,coordinate)-1));
        }
        pairs(row,:)=[norm_a*trial(1,1:5)/norm(trial(1,1:5)),
            norm_b*trial(1,6:10)/norm(trial(1,6:10))];
    }
    return pairs;
}

function matrix chaos_local_initials(matrix initials,matrix center,real radius) {
    matrix nearby=initials;
    nearby(1,:)=center;
    for (row=2:size(initials,1)) {
        nearby(row,:)=center+radius*norm(center)*initials(row,:);
    }
    return nearby;
}

function integer chaos_same_neighborhood(matrix left,matrix right,real radius) {
    matrix left_a=left(1,1:5);
    matrix right_a=right(1,1:5);
    matrix left_b=left(1,6:10);
    matrix right_b=right(1,6:10);
    real distance_a=norm(left_a-right_a)/max(norm(left_a),norm(right_a));
    real distance_b=norm(left_b-right_b)/max(norm(left_b),norm(right_b));
    if (distance_a<=radius && distance_b<=radius) { return 1; }
    return 0;
}

% Each row carries an immutable anchor pair (1:10), the best pending seed
% pair (11:20), its initial state (21:25), score (26) and tried flag (27).
% The bank retains tried anchors for the whole campaign.
function matrix chaos_offer_refinement(matrix bank,matrix pair,matrix initial,real score,real family_radius) {
    matrix a=pair(1,1:5);
    matrix b=pair(1,6:10);
    if (chaos_active_count(a)==1 && chaos_active_count(b)==1) { return bank; }
    for (slot=1:size(bank,1)) {
        if (bank(slot,26)==0) {
            bank(slot,:)=[pair,pair,initial,score,0];
            return bank;
        }
        if (chaos_same_neighborhood(bank(slot,1:10),pair,family_radius)==1) {
            if (bank(slot,27)==0 && score>bank(slot,26)) {
                bank(slot,11:26)=[pair,initial,score];
            }
            return bank;
        }
    }
    return bank;
}

function integer chaos_next_refinement(matrix bank) {
    integer selected=0;
    real best=0;
    for (slot=1:size(bank,1)) {
        if (bank(slot,26)==0) { break; }
        if (bank(slot,27)==0 && bank(slot,26)>best) {
            best=bank(slot,26);
            selected=slot;
        }
    }
    return selected;
}

function record screening_options(matrix pairs,integer requested,boolean focus,real minimum_stretch,real gamma_value) {
    return options(parameter_rows=pairs,gammas=[gamma_value],threads=requested,batch_size=2*requested,spare_workers=1,
        t1=60,transient=20,sample_step=0.02,method="erk",rtol=1e-6,atol=1e-8,
        min_return_time=1,return_tolerance=0.07,escape_radius=40,
        chaos_screen=focus,stretch_windows=4,stretch_minimum=minimum_stretch,stretch_step=1,
        max_runs=256,max_steps=50000,max_seconds=2,max_wall_seconds=120,
        max_native_operations=500000000);
}

function record validation_options(matrix horizons,integer requested,integer maximum_intervals,real minimum_growth,
    boolean focus,integer maximum_steps,integer maximum_seconds,integer batch_size) {
    return options(method="bdf",horizons=horizons,tightening=0.1,
        sample_step=0.02,rtol=1e-9,atol=1e-11,threads=requested,spare_workers=1,lyapunov=1,compare_method=1,
        qr_step=0.5,max_intervals=maximum_intervals,minimum_positive=minimum_growth,minimum_observation=50,
        lyapunov_tolerance=0.1,chaos_search=focus,refine_periodic=1,periodic_tolerance=1e-8,
        max_steps=maximum_steps,max_seconds=maximum_seconds,max_wall_seconds=240,max_native_operations=500000000,
        batch_size=batch_size,allow_empty=1);
}

function string word_name(integer word) {
    if (word==1) { return "B*(p*p)"; }
    if (word==2) { return "(B*p)*p"; }
    if (word==3) { return "(p*B)*p"; }
    if (word==4) { return "p*(B*p)"; }
    if (word==5) { return "(p*p)*B"; }
    return "p*(p*B)";
}

function record screen_word(real word,matrix initials,record settings) {
    if (word==1) { return discover(word_bpp_right,initials,settings); }
    if (word==2) { return discover(word_bpp_left,initials,settings); }
    if (word==3) { return discover(word_pbp_left,initials,settings); }
    if (word==4) { return discover(word_pbp_right,initials,settings); }
    if (word==5) { return discover(word_ppb_left,initials,settings); }
    return discover(word_ppb_right,initials,settings);
}

function record validate_word(real word,record screen,matrix selected,record settings) {
    if (word==1) { return verifyexperiment(word_bpp_right,screen,selected,settings); }
    if (word==2) { return verifyexperiment(word_bpp_left,screen,selected,settings); }
    if (word==3) { return verifyexperiment(word_pbp_left,screen,selected,settings); }
    if (word==4) { return verifyexperiment(word_pbp_right,screen,selected,settings); }
    if (word==5) { return verifyexperiment(word_ppb_left,screen,selected,settings); }
    return verifyexperiment(word_ppb_right,screen,selected,settings);
}

function string save_word(integer word,record evidence,integer row,integer id,string destination,record images) {
    if (word==1) { return exportodecandidate(word_bpp_right,evidence,row,id,destination,"flat",images); }
    if (word==2) { return exportodecandidate(word_bpp_left,evidence,row,id,destination,"flat",images); }
    if (word==3) { return exportodecandidate(word_pbp_left,evidence,row,id,destination,"flat",images); }
    if (word==4) { return exportodecandidate(word_pbp_right,evidence,row,id,destination,"flat",images); }
    if (word==5) { return exportodecandidate(word_ppb_left,evidence,row,id,destination,"flat",images); }
    return exportodecandidate(word_ppb_right,evidence,row,id,destination,"flat",images);
}

function record replay_word(integer word,record evidence,integer row) {
    if (word==1) { return verifyrun(word_bpp_right,evidence,row); }
    if (word==2) { return verifyrun(word_bpp_left,evidence,row); }
    if (word==3) { return verifyrun(word_pbp_left,evidence,row); }
    if (word==4) { return verifyrun(word_pbp_right,evidence,row); }
    if (word==5) { return verifyrun(word_ppb_left,evidence,row); }
    return verifyrun(word_ppb_right,evidence,row);
}

function integer family_at_quota(matrix history,matrix rows,matrix parameters,integer word,real radius,integer quota) {
    integer neighbors=0;
    for (index=1:numel(rows)) {
        real entry=rows(index);
        if (history(entry,11)==word &&
            chaos_same_neighborhood(history(entry,1:10),parameters,radius)==1) {
            neighbors=neighbors+1;
            if (neighbors>=quota) { return 1; }
        }
    }
    return 0;
}

function matrix chaos_trajectory_signature(matrix values,matrix times,real transient) {
    integer time_count=size(values,1);
    assert(time_count==numel(times) && size(values,2)==5 && time_count>=3,
        "Trajectory fingerprint needs the five coordinates and replay times");
    real step=times(2)-times(1);
    assert(step>0,"Trajectory fingerprint needs an increasing replay grid");
    real first=max(1,min(time_count-2,1+ceil(transient/step)));
    real stride=max(1,ceil((time_count-first)/1023));
    matrix sampled=values(first:stride:time_count,:);
    matrix centered=sampled-ones(size(sampled,1),1)*mean(sampled,1);
    real scale=norm(centered,"fro")/sqrt(size(centered,1));
    matrix signature=zeros(1,14);
    if (scale==0) { return signature; }
    matrix normalized=centered*(1/scale);
    record spectrum=svd(covariance(normalized));
    for (index=1:5) {
        signature(index)=spectrum.S(index,index)*(size(sampled,1)-1)/size(sampled,1);
    }
    matrix lengths=sqrt(sum(normalized.*normalized,2));
    matrix radii=quantile(lengths,[0.10,0.25,0.50,0.75,0.90]);
    for (index=1:5) {
        signature(index+5)=radii(index)/(1+radii(index));
    }

    % Mean squared displacement samples the time scales without matching phases.
    matrix lags=[0.5,2,6,16];
    for (index=1:4) {
        real lag_rows=max(1,min(floor((time_count-first)/2),floor(lags(index)/step+0.5)));
        matrix differences=values(first+lag_rows:stride:time_count,:)-
            values(first:stride:time_count-lag_rows,:);
        real movement=norm(differences,"fro")/(scale*sqrt(2*size(differences,1)));
        signature(index+10)=movement/(1+movement);
    }
    return signature;
}

function integer similar_trajectory(matrix history,matrix rows,matrix profile,real radius) {
    integer used=numel(rows);
    if (used==0) { return 0; }
    matrix differences=history(rows,:)-ones(used,1)*profile;
    % Covariance shape, radii and lagged motion each carry one third of the weight.
    matrix weights=[ones(10,1)/15;ones(4,1)/12];
    matrix distances=(differences.*differences)*weights;
    matrix closest=min(distances);
    if (closest(1)<radius*radius) { return 1; }
    return 0;
}

function matrix shortlist(matrix codes,matrix available,matrix weakest_by_run,matrix average_by_run,
    matrix positive_windows,matrix complex_slices,boolean focus,integer include_periodic,integer limit,
    real minimum_stretch) {
    matrix selected=zeros(1,numel(codes));
    integer count=0;
    if (focus==false) {
        for (id=1:numel(codes)) {
            if (codes(id)==3 || codes(id)==4) {
                count=count+1;
                selected(count)=id;
            }
        }
    } else {
        matrix scores=zeros(1,numel(codes));
        for (id=1:numel(codes)) {
            if (include_periodic && (codes(id)==3 || codes(id)==4)) {
                scores(id)=1;
            }
            if (available(id)==1 && codes(id)!=2 && complex_slices(id)==0) {
                real weakest=weakest_by_run(id);
                real average=average_by_run(id);
                if (weakest>=minimum_stretch) {
                    scores(id)=3+weakest/(1+weakest);
                } else {
                    if (positive_windows(id)>=3 && average>=minimum_stretch) {
                        scores(id)=2+average/(1+average);
                    }
                }
            }
        }
        for (slot=1:min(limit,numel(codes))) {
            integer best=0;
            real score=0;
            for (id=1:numel(codes)) {
                if (scores(id)>score) {
                    score=scores(id);
                    best=id;
                }
            }
            if (best==0) { break; }
            count=count+1;
            selected(count)=best;
            scores(best)=0;
        }
    }
    if (count==0) { return []; }
    return selected(1:count);
}

function record evaluate_group(integer group,matrix gammas,matrix pairs,matrix initials,matrix complex_slices,
    integer workers,boolean chaos_focus,integer include_periodic,integer validations_per_word,real screen_minimum,
    record validation) {
    real gamma_index=floor((group-1)/6)+1;
    real word=group-6*(gamma_index-1);
    record settings=screening_options(pairs,workers,chaos_focus,screen_minimum,gammas(gamma_index));
    record screen=screen_word(word,initials,settings);
    assert(screen.completed==screen.runs,"Discovery batch ended before every row was processed");
    matrix selected=[];
    if (chaos_focus) {
        selected=shortlist(screen.status_codes,screen.stretch_available,screen.stretch_scores,screen.stretch_exponents,
            screen.stretch_positive_windows,complex_slices,chaos_focus,include_periodic,validations_per_word,screen_minimum);
    } else {
        selected=shortlist(screen.status_codes,[],[],[],[],complex_slices,chaos_focus,include_periodic,
            validations_per_word,screen_minimum);
    }
    return options(screen=screen,verified=validate_word(word,screen,selected,validation));
}

function integer targets_met(boolean focus,integer chaotic,integer periodic,integer target,integer periodic_target) {
    if (focus) {
        if (chaotic>=target && periodic>=periodic_target) { return 1; }
    } else {
        if (periodic>=target) { return 1; }
    }
    return 0;
}

function string lane_name(integer lane) {
    if (lane==1) { return "ternary baseline"; }
    if (lane==2) { return "sparse coefficients"; }
    if (lane==3) { return "broader coefficients"; }
    return "local refinement";
}

matrix gamma_values=[gamma_min];
if (gamma_samples>1) {
    gamma_values=linspace(gamma_min,gamma_max,gamma_samples);
    for (sample=2:gamma_samples) {
        assert(gamma_values(sample)>gamma_values(sample-1),"Choose a wider gamma interval or fewer samples");
    }
}
matrix directions=pentdirections();
matrix nonreal=zeros(240,5);
integer count_nonreal=0;
for (d=1:size(directions,1)) {
    if (norm(directions(d,2:5))>0) {
        count_nonreal=count_nonreal+1;
        nonreal(count_nonreal,:)=directions(d,:);
    }
}
assert(count_nonreal==240);
integer total_pairs=242*240*numel(quadratic_strengths);
assert(first_pair>=1 && first_pair<=total_pairs,"first_pair is outside the finite catalogue");
integer sparse_a=chaos_support_count(directions,sparse_maximum);
integer sparse_b=chaos_support_count(nonreal,sparse_maximum);
matrix ordered_a=chaos_support_order(directions,sparse_maximum);
matrix ordered_b=chaos_support_order(nonreal,sparse_maximum);
integer sparse_pairs=sparse_a*sparse_b*numel(quadratic_strengths);
integer broader_pairs=total_pairs-sparse_pairs;
integer next_baseline=first_pair;
integer next_sparse=first_pair;
integer next_broader=first_pair;
% Prime 65537 is coprime to each catalogue size for all allowed scale counts.
integer baseline_stride=65537;
integer sparse_stride=65537;
integer broader_stride=65537;
integer baseline_offset=0;
integer sparse_offset=0;
integer broader_offset=0;
integer initial_stride=113;
integer initial_offset=17;
integer effective_seed=shuffle_seed;
if (shuffle_order || chaos_focus) {
    if (effective_seed==0) {
        effective_seed=rng("shuffle");
    } else {
        rng(effective_seed);
    }
}
if (shuffle_order) {
    if (chaos_focus) {
        sparse_stride=sample_coprime_stride(sparse_pairs);
        sparse_offset=randi(sparse_pairs)-1;
        broader_stride=sample_coprime_stride(broader_pairs);
        broader_offset=randi(broader_pairs)-1;
    } else {
        baseline_stride=sample_coprime_stride(total_pairs);
        baseline_offset=randi(total_pairs)-1;
    }
    initial_stride=sample_coprime_stride(242);
    initial_offset=randi(242)-1;
}
matrix initials=zeros(initial_guesses_per_model,5);
for (guess=1:initial_guesses_per_model) {
    real raw=initial_stride*(guess-1)+initial_offset;
    real index=raw-242*floor(raw/242)+1;
    initials(guess,:)=directions(index,:);
}

matrix validation_horizons=[120,240];
if (chaos_focus) { validation_horizons=chaos_horizons; }
integer horizon_count=numel(validation_horizons);
integer verification_seconds=8;
integer verification_steps=160000;
integer verification_intervals=4096;
if (chaos_focus) {
    verification_seconds=chaos_max_seconds;
    verification_steps=chaos_max_steps;
    if (chaos_horizons(2)>1000) { verification_intervals=16384; }
}
record validation=validation_options(validation_horizons,workers,verification_intervals,validation_minimum,
    chaos_focus,verification_steps,verification_seconds,validation_batch_size);
record single_worker_validation=validation_options(validation_horizons,1,verification_intervals,validation_minimum,
    chaos_focus,verification_steps,verification_seconds,validation_batch_size);
string destination=newcandidaterun("results");
integer chaotic_count=0;
integer periodic_count=0;
integer saved=0;
integer global_pairs_done=0;
integer latest_global_lane=3;
integer global_batches_since_local=0;
integer batch=0;
integer queue_admissions=0;
integer admission_limit=parlimits().admissions;
boolean queue_limit_reported=false;
matrix refinement_bank=zeros(local_neighborhoods,27);
matrix local_saved=zeros(local_neighborhoods,gamma_samples);
% Columns are screened trajectories, verification attempts, periodic hits and chaos hits.
matrix tallies=zeros(4,4);
% Per gamma, record screens, validation attempts, distinct chaotic and periodic saves, and similar saves.
matrix gamma_tallies=zeros(gamma_samples,5);
integer periodic_goal=target_periodic_candidates;
if (chaos_focus==false) { periodic_goal=target_candidates; }
integer archive_capacity=target_candidates;
% A matched sweep can save beyond the target in its final batch.
if (gamma_samples>1 || archive_capacity>4096) { archive_capacity=4096; }
matrix coefficient_archive=zeros(archive_capacity,12);
matrix trajectory_archive=[];
integer archive_used=0;
integer archive_next=1;
integer coefficient_variants=0;
integer trajectory_variants=0;
integer similar_saved=0;

if (chaos_focus) {
    displayprogress("Target chaotic models",target_candidates,"optional periodic models",target_periodic_candidates,
        "workers",workers,"seed",effective_seed);
    displayprogress("Global catalogue pairs sparse",sparse_pairs,"broader",broader_pairs,
        "initial guesses per word and pair",initial_guesses_per_model);
} else {
    displayprogress("Target periodic models",target_candidates,"workers",workers,"catalogue pairs",total_pairs,
        "initial guesses per word and pair",initial_guesses_per_model);
}
if (shuffle_order) {
    if (chaos_focus) {
        displayprogress("Sparse stride",sparse_stride,"offset",sparse_offset,
            "broader stride",broader_stride,"offset",broader_offset);
    } else {
        displayprogress("Catalogue stride",baseline_stride,"offset",baseline_offset);
    }
    displayprogress("Initial stride",initial_stride,"offset",initial_offset);
}
displayprogress("Gamma values",gamma_values);
displayprogress("Candidate output folder",destination);

while (targets_met(chaos_focus,chaotic_count,periodic_count,target_candidates,target_periodic_candidates)==0) {
    integer lane=1;
    integer first=next_baseline;
    integer extent=total_pairs;
    if (chaos_focus) {
        lane=5-latest_global_lane;
        if (lane==2 && next_sparse>sparse_pairs) { lane=3; }
        if (lane==3 && next_broader>broader_pairs) { lane=2; }
        if (lane==2) {
            first=next_sparse;
            extent=sparse_pairs;
        } else {
            first=next_broader;
            extent=broader_pairs;
        }
    }
    if (first>extent || (global_pair_budget>0 && global_pairs_done>=global_pair_budget)) { break; }
    integer batch_count=coefficient_pairs_per_batch;
    matrix batch_initials=initials;
    matrix pairs=zeros(1,10);
    integer local_seed=0;
    if (chaos_focus && local_pairs_per_batch>0 && global_batches_since_local>=2) {
        local_seed=chaos_next_refinement(refinement_bank);
    }
    if (local_seed>0) {
        lane=4;
        batch_count=local_pairs_per_batch;
        pairs=chaos_local_batch(refinement_bank(local_seed,11:20),batch_count,local_radius);
        batch_initials=chaos_local_initials(initials,refinement_bank(local_seed,21:25),local_radius);
        refinement_bank(local_seed,27)=1;
        global_batches_since_local=0;
    } else {
        if (first+batch_count-1>extent) { batch_count=extent-first+1; }
        if (global_pair_budget>0 && global_pairs_done+batch_count>global_pair_budget) {
            batch_count=global_pair_budget-global_pairs_done;
        }
        if (lane==1) {
            pairs=coefficient_batch(directions,nonreal,quadratic_strengths,first,batch_count,
                baseline_stride,baseline_offset);
            next_baseline=first+batch_count;
        } else {
            if (lane==2) {
                pairs=chaos_global_batch(ordered_a,ordered_b,quadratic_strengths,sparse_a,sparse_b,1,
                    first,batch_count,sparse_stride,sparse_offset,1);
                next_sparse=first+batch_count;
            } else {
                pairs=chaos_global_batch(ordered_a,ordered_b,quadratic_strengths,sparse_a,sparse_b,0,
                    first,batch_count,broader_stride,broader_offset,1);
                next_broader=first+batch_count;
            }
            latest_global_lane=lane;
        }
        global_pairs_done=global_pairs_done+batch_count;
        global_batches_since_local=global_batches_since_local+1;
    }

    matrix complex_slices=complex_slice_starts(pairs,batch_initials);
    batch=batch+1;
    if (lane==4) {
        displayprogress("Batch",batch,lane_name(lane),"neighborhood",local_seed,
            "coefficient pairs",batch_count,"seed exponent",refinement_bank(local_seed,26));
    } else {
        displayprogress("Batch",batch,lane_name(lane),"coefficient pairs",first,"through",first+batch_count-1);
    }
    matrix slice_count=sum(complex_slices);
    if (slice_count(1)>0) {
        displayprogress("Shared complex-slice starts excluded from chaos",slice_count(1),"per word");
    }
    % Match the entire batch across gamma values. A target reached partway through
    % a sweep takes effect when the next batch is selected.
    integer batch_chaos_start=chaotic_count;
    integer batch_periodic_start=periodic_count;
    integer include_periodic=0;
    if (batch_periodic_start<target_periodic_candidates) { include_periodic=1; }
    integer last_queued=1;
    integer lane_workers=workers;
    if (workers>1) { lane_workers=workers-1; }
    % In a fixed-gamma chaos run, reaching the optional periodic quota can
    % change the shortlist for the next word. Evaluate that prefix in order.
    if (async_groups && workers>1 && (gamma_samples>1 || chaos_focus==false || include_periodic==0)) {
        if (queue_admissions+lane_workers<=admission_limit) {
            last_queued=6*gamma_samples;
            displayprogress("Queued word/gamma groups",last_queued,"workers requested",workers);
        } else if (queue_limit_reported==false) {
            displayprogress("Queue task allowance reached. Continuing with native parallelism within each group.");
            queue_limit_reported=true;
        }
    }
    callback group_job=@(integer group)=>evaluate_group(group,gamma_values,pairs,batch_initials,complex_slices,
        workers,chaos_focus,include_periodic,validations_per_word,screen_minimum,validation);
    stream<record> groups=parmap_async(group_job,2:last_queued,
        options(workers=lane_workers,schedule="dynamic",grain=1,queue=workers,seed=0,ordered=1));
    queue_admissions=queue_admissions+parstreaminfo(groups).admissions;
    % The owner accounts for one slot while the queue uses the rest.
    integer owner_workers=workers;
    record owner_validation=validation;
    if (last_queued>1) {
        owner_workers=1;
        owner_validation=single_worker_validation;
    }
    record result=evaluate_group(1,gamma_values,pairs,batch_initials,complex_slices,
        owner_workers,chaos_focus,include_periodic,validations_per_word,screen_minimum,owner_validation);
    integer group_index=0;
    for (gamma_index=1:gamma_samples) {
        real gamma_value=gamma_values(gamma_index);
        if (gamma_samples>1) { displayprogress("Gamma",gamma_value,"sample",gamma_index,"of",gamma_samples); }
        for (word=1:6) {
            if (gamma_samples==1 && chaos_focus==false && saved>=target_candidates) { break; }
            group_index=group_index+1;
            if (group_index>1) {
                if (last_queued>1) {
                    record item=parreceive(groups,options(timeout=3));
                    while (item.state=="timeout") {
                        record waiting=parstreaminfo(groups);
                        displayprogress("Queue waiting for group",group_index,"of",last_queued,
                            "completed groups buffered",waiting.queued,"active scheduled workers",waiting.workers_active);
                        item=parreceive(groups,options(timeout=3));
                    }
                    assert(item.state=="succeeded",item.error_message);
                    assert(item.row==group_index-1,"The queue returned a group out of order");
                    result=item.value;
                } else {
                    if (gamma_samples==1 && periodic_count>=target_periodic_candidates) { include_periodic=0; }
                    result=evaluate_group(group_index,gamma_values,pairs,batch_initials,complex_slices,
                        workers,chaos_focus,include_periodic,validations_per_word,screen_minimum,validation);
                }
            }
            record screen=result.screen;
            record evidence=result.verified;
            assert(evidence.completed==horizon_count*evidence.selected,"Validation batch ended before both horizons completed");
            displayprogress("Discovery",word,"of 6",word_name(word),"screened",screen.completed);
            tallies(lane,1)=tallies(lane,1)+screen.completed;
            gamma_tallies(gamma_index,1)=gamma_tallies(gamma_index,1)+screen.completed;
            matrix retained=zeros(2,batch_count);
            integer final_offset=(horizon_count-1)*evidence.selected;
            for (first_case=1:validation_batch_size:evidence.selected) {
                if (gamma_samples==1 && chaos_focus==false && saved>=target_candidates) { break; }
                integer last_case=first_case+validation_batch_size-1;
                if (last_case>evidence.selected) { last_case=evidence.selected; }
                integer checked=last_case-first_case+1;
                displayprogress("Validation",word,"of 6",word_name(word),"shortlist rows",first_case,
                    "through",last_case,"of",evidence.selected,"completed");
                tallies(lane,2)=tallies(lane,2)+checked;
                gamma_tallies(gamma_index,2)=gamma_tallies(gamma_index,2)+checked;
                for (r=final_offset+first_case:final_offset+last_case) {
                    real run_id=evidence.run_ids(r);
                    integer category=0;
                    if (chaos_focus && evidence.status_codes(r)==10 && evidence.lyapunov_available(r)==1 &&
                        complex_slices(run_id)==0) { category=2; }
                    if (evidence.status_codes(r)==4 && evidence.periodic_converged(r)==1) { category=1; }
                    if (category==0) { continue; }
                    real pair=floor((run_id-1)/initial_guesses_per_model)+1;
                    if (chaos_focus && category==2) {
                        real persistence=evidence.persistent_lyapunov(r);
                        % Keep the strongest confirmed start for this pair in the current verification call.
                        integer stronger_start=0;
                        for (q=r+1:final_offset+last_case) {
                            if (evidence.status_codes(q)==10 &&
                                complex_slices(evidence.run_ids(q))==0 &&
                                evidence.persistent_lyapunov(q)>persistence &&
                                floor((evidence.run_ids(q)-1)/initial_guesses_per_model)+1==pair) {
                                stronger_start=1;
                                break;
                            }
                        }
                        if (stronger_start==1) { continue; }
                        if (lane!=4 && local_pairs_per_batch>0) {
                            refinement_bank=chaos_offer_refinement(refinement_bank,pairs(pair,:),
                                screen.initials(run_id,:),persistence,local_neighborhood_radius);
                        }
                    }
                    if (retained(category,pair)==1) { continue; }
                    retained(category,pair)=1;
                    tallies(lane,category+2)=tallies(lane,category+2)+1;
                    integer chaos_for_target=chaotic_count;
                    integer periodic_for_target=periodic_count;
                    if (gamma_samples>1) {
                        chaos_for_target=batch_chaos_start;
                        periodic_for_target=batch_periodic_start;
                    }
                    integer save_candidate=0;
                    if ((category==2 && chaos_for_target<target_candidates) ||
                        (category==1 && periodic_for_target<periodic_goal)) { save_candidate=1; }
                    if (local_seed>0) {
                        if (local_saved(local_seed,gamma_index)>=local_candidates_per_neighborhood) { save_candidate=0; }
                    }
                    integer archive_chaos=0;
                    if (chaos_focus && category==2 &&
                        (coefficient_family_radius>0 || trajectory_minimum_distance>0)) {
                        archive_chaos=1;
                    }
                    if (save_candidate==0 && (archive_chaos==0 || save_similar_plots==false)) { continue; }

                    integer similar=0;
                    matrix profile=[];
                    if (archive_chaos==1) {
                        matrix archive_rows=[];
                        if (archive_used>0) {
                            archive_rows=find(abs(coefficient_archive(1:archive_used,12)-gamma_index)<0.5);
                        }
                        if (coefficient_family_radius>0 && family_at_quota(coefficient_archive,archive_rows,
                            pairs(pair,:),word,coefficient_family_radius,candidates_per_word_and_family)==1) {
                            coefficient_variants=coefficient_variants+1;
                            similar=1;
                        }
                        if (similar==0 && trajectory_minimum_distance>0) {
                            record replay=replay_word(word,evidence,r);
                            profile=chaos_trajectory_signature(replay.values,replay.t,evidence.settings.transient);
                            if (similar_trajectory(trajectory_archive,archive_rows,profile,trajectory_minimum_distance)==1) {
                                trajectory_variants=trajectory_variants+1;
                                similar=1;
                            }
                        }
                    }
                    if ((similar==1 && save_similar_plots==false) || (similar==0 && save_candidate==0)) { continue; }

                    string path=save_word(word,evidence,r,saved+1,destination,candidate_images);
                    saved=saved+1;
                    if (show_lyapunov) {
                        if (evidence.lyapunov_available(r)==1) {
                            displayprogress("Largest finite-time Lyapunov exponent",evidence.largest_lyapunov(r),path);
                        } else {
                            displayprogress("Largest finite-time Lyapunov exponent unavailable",path);
                        }
                    }
                    if (similar==1) {
                        similar_saved=similar_saved+1;
                        gamma_tallies(gamma_index,5)=gamma_tallies(gamma_index,5)+1;
                        displayprogress("Saved similar case",word_name(word),path,"distinct chaotic",chaotic_count);
                        continue;
                    }
                    if (archive_chaos==1) {
                        coefficient_archive(archive_next,:)=[pairs(pair,:),word,gamma_index];
                        if (trajectory_minimum_distance>0) {
                            if (archive_used==0) { trajectory_archive=zeros(archive_capacity,numel(profile)); }
                            trajectory_archive(archive_next,:)=profile;
                        }
                        if (archive_used<archive_capacity) { archive_used=archive_used+1; }
                        archive_next=archive_next+1;
                        if (archive_next>archive_capacity) { archive_next=1; }
                    }
                    if (local_seed>0) {
                        local_saved(local_seed,gamma_index)=local_saved(local_seed,gamma_index)+1;
                    }
                    if (category==2) {
                        chaotic_count=chaotic_count+1;
                        gamma_tallies(gamma_index,3)=gamma_tallies(gamma_index,3)+1;
                    } else {
                        periodic_count=periodic_count+1;
                        gamma_tallies(gamma_index,4)=gamma_tallies(gamma_index,4)+1;
                    }
                    displayprogress("Saved",path,"chaotic",chaotic_count,"periodic",periodic_count);
                }
            }
        }
    }
    if (last_queued>1) {
        record pipeline=parstreaminfo(groups);
        displayprogress("Queue results received",pipeline.received,"peak scheduled workers",pipeline.workers_peak,
            "peak queued groups",pipeline.queue_high_water);
    }
    parclose(groups);
    displayprogress("Campaign screened",sum(tallies(:,1)),"sent to validation",sum(tallies(:,2)),
        "chaotic saved",chaotic_count,"periodic saved",periodic_count);
    if (coefficient_variants+trajectory_variants>0) {
        displayprogress("Similar verified cases",coefficient_variants,"coefficient variants",
            trajectory_variants,"trajectory variants",similar_saved,"exported");
    }
}

for (gamma_index=1:gamma_samples) {
    displayprogress("Gamma summary",gamma_values(gamma_index),"screened",gamma_tallies(gamma_index,1),
        "sent to validation",gamma_tallies(gamma_index,2),"chaotic saved",gamma_tallies(gamma_index,3),
        "periodic saved",gamma_tallies(gamma_index,4),"similar exports",gamma_tallies(gamma_index,5));
}
for (lane=1:4) {
    if (tallies(lane,1)>0) {
        displayprogress(lane_name(lane),"screened",tallies(lane,1),"sent to validation",tallies(lane,2),
            "periodic hits",tallies(lane,3),"chaotic hits",tallies(lane,4));
    }
}
if (targets_met(chaos_focus,chaotic_count,periodic_count,target_candidates,target_periodic_candidates)==1) {
    displayprogress("Target reached",chaotic_count+periodic_count,"counted",similar_saved,"similar exports in",destination);
} else {
    displayprogress("Global search budget exhausted",chaotic_count+periodic_count,"counted",
        similar_saved,"similar exports in",destination);
}
