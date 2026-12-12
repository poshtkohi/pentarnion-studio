void testCoupledDifferentialCharts() {
    {
        ScalarContext context;
        const auto normal=run(context,"differential_normal_form",{"v-w"},{"x","v","y","w"},
              {{"jet_columns",2},{"queries",{"w"}},{"ranking","weighted_orderly"},{"ranking_weights",{0,3}}});
        check(normal.at("variables")==json({"w","y","v","x"}) &&
              equal(context,normal.at("entries").front(),"v"),
              "weighted orderly normal form did not rank or reduce coupled jets exactly");
    }
#ifdef PENTA_HAVE_FLINT
    {
        ScalarContext context;
        const auto result=run(context,"differential_characteristic_decompose",{"v^2-x","w-v"},
             {"x","v","y","w"},{{"jet_columns",2},{"jet_rows",2}});
        check(result.at("outcome")=="decomposed"&&result.at("complete")==1&&
              result.at("component_count")==2&&result.at("singular_split_count")==1,
              "coupled characteristic splitting did not cover its regular and persistent singular branches");
        check(std::ranges::any_of(result.at("components"),[&](const auto& component) {
            return component.at("leader_orders")==json({0,1})&&
                   equal(context,component.at("jet_formulas").at(1),"0");
        }),"singular determinant did not force an exactly lower leader profile");
    }
    {
        ScalarContext context;
        const auto free=run(context,"differential_characteristic_decompose",{"w-v"},{"x","v","y","w"},
                            {{"jet_columns",2},{"jet_rows",2}});
        check(free.at("complete")==1&&free.at("free_rate_component_count")==1,
              "a shared velocity was not certified with an arbitrary acceleration");
        const auto& branch=free.at("components").front();
        check(branch.at("independent_free_rates").size()==1&&
              free.at("splits").back().contains("arbitrary_control_jet_identity"),
              "the branch lost its verified free rate or its identities");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",{"x-v^2","y-2*x","w-2*v"},
             {"x","v","a","y","w","b"},{{"jet_columns",3},
              {"initial_jet",{"0","0","1/2","0","0","1"}}});
        check(result.at("outcome")=="verified"&&result.at("source_jet_singular")==1&&
              result.at("chart_method")=="automatic_coupled_contact_chart"&&
              result.at("chart_certificate").at("removable_contact_pivot")==true&&
              equal(context,result.at("chart_rates").front(),"1/2"),
              "automatic coupled higher-order chart failed to verify its removable contact pivot");
    }
    {
        ScalarContext context;
        const auto branch=run(context,"differential_characteristic_decompose",{"v-y*w","a-w^2-y*b"},
            {"x","v","a","y","w","b"},{{"jet_columns",3},{"jet_rows",2}});
        check(branch.at("complete")==1&&branch.at("free_rate_component_count")==1,
              "the nonlinear rank-one branch did not certify all control jets");
        const auto& component=branch.at("components").front();
        const auto& control=component.at("independent_free_rates").front().at("symbols").front().get_ref<const std::string&>();
        check(equal(context,component.at("jet_formulas").at(2),("w^2+y*"+control).c_str())&&
              equal(context,component.at("jet_formulas").at(5),control.c_str()),
              "the reconstructed acceleration lost its nonlinear control coefficient");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",{"v-y*w","a-w^2-y*b"},
             {"x","v","a","y","w","b"},{{"jet_columns",3},
              {"initial_jet",{"0","2","7","1","2","3"}}});
        check(result.at("outcome")=="verified"&&result.at("source_jet_rank")==1&&
              result.at("free_chart_rate_count")==1&&result.at("chart_method")=="automatic_free_rate_contact_chart",
              "a rank-one coupled analytic jet did not preserve its selected free acceleration");
        const auto& choices=result.at("chart_certificate").at("chosen_constant_free_rates");
        check(choices.size()==1&&
              ((choices.front().at("coordinate")=="w"&&equal(context,choices.front().at("rate"),"3"))||
               (choices.front().at("coordinate")=="v"&&equal(context,choices.front().at("rate"),"7"))),
              "the analytic certificate omitted the anchored control rate");
    }
    {
        ScalarContext context;
        const auto hidden=run(context,"differential_characteristic_decompose",{"x","v-y"},
            {"x","v","y","w","z","c"},{{"jet_columns",2},{"jet_rows",3}});
        check(hidden.at("complete")==1&&hidden.at("hidden_constraint_rounds")==1&&
              hidden.at("free_rate_component_count")==1,
              "forced hidden tangencies did not produce a verified free-rate branch");
        const auto& proof=hidden.at("splits").front();
        check(proof.at("kind")=="free_rate_compatibility_projection"&&
              proof.at("control_elimination").at("projected_constraints").size()>0&&
              proof.at("globally_necessary_products").front().at("available_total_derivatives").size()>0,
              "hidden compatibility omitted its exact projection and prolongation evidence");
        const auto& family=hidden.at("components").front();
        const auto& rates=family.at("independent_free_rates");
        check(rates.size()==1&&rates.front().at("state")==3&&
              equal(context,family.at("jet_formulas").at(1),"0")&&
              equal(context,family.at("jet_formulas").at(3),"0"),
              "the two forced rates were not separated from the remaining arbitrary rate");
    }
    {
        ScalarContext context;
        const auto result=run(context,"differential_characteristic_decompose",{"x^2-1","v-y"},
            {"x","v","y","w","z","c"},{{"jet_columns",2},{"jet_rows",3}});
        check(result.at("complete")==1&&result.at("free_rate_component_count")==2,
              "localized compatibility lost one of the two exact admissible branches");
        const auto& split=result.at("splits").front();
        const auto& product=split.at("globally_necessary_products").front();
        check(equal(context,split.at("pivot"),"2*x")&&equal(context,product.at("projected"),"y")&&
              equal(context,product.at("multiplied_by_pivot"),"2*x*y"),
              "projection did not guard the new equation with its nonconstant pivot");
    }
    {
        ScalarContext context;
        const auto result=run(context,"differential_characteristic_decompose",{"x^2-y^2","v-y","w"},
            {"x","v","y","w","z","c"},{{"jet_columns",2},{"jet_rows",3}});
        check(result.at("complete")==1&&result.at("free_rate_component_count")==1,
              "an empty localized chart discarded its viable zero-pivot complement");
        const auto& split=result.at("splits").front();
        const auto& product=split.at("globally_necessary_products").front();
        check(equal(context,product.at("projected"),"1")&&
              equal(context,product.at("multiplied_by_pivot"),"2*x")&&
              equal(context,result.at("components").front().at("jet_formulas").at(0),"x"),
              "a localized contradiction was applied as an unconditional unit");
    }
    {
        ScalarContext context;
        const auto lifted=run(context,"dae_analytic_lift",{"x","v-y"},{"x","v","y","w","z","c"},
            {{"jet_columns",2},{"initial_jet",{"0","0","0","0","2","3"}}});
        check(lifted.at("outcome")=="verified"&&
              lifted.at("chart_certificate").at("contact_prolongation").size()>=2,
              "the anchored free analytic branch did not lift through the hidden constraints");
        const auto impossible=run(context,"dae_analytic_lift",{"x","v-y"},{"x","v","y","w","z","c"},
            {{"jet_columns",2},{"initial_jet",{"0","1","1","0","2","3"}}});
        check(impossible.at("outcome")=="initial_jet_mismatch"&&impossible.contains("chart_certificate"),
              "a formally consistent but non-integrable anchor was accepted or lacked an exact witness");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",{"a+x-t"},{"x","v","a"},
             {{"jet_columns",3},{"time","t"},{"time_initial","1"},{"initial_jet",{"0","0","1"}}});
        check(result.at("outcome")=="verified"&&result.at("independent_coordinates")==2&&
              equal(context,result.at("chart_rates").at(2),"1"),
              "automatic clocked higher-order chart did not recover a regular contact field");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",
            {"v^3+v-x^2-y^2-1","w^3+w-x-v+2","x*(v^3+v-x^2-y^2-1)-w*(w^3+w-x-v+2)"},
            {"x","v","y","w"},{{"jet_columns",2},{"initial_jet",{"1","1","0","0"}}});
        check(result.at("outcome")=="verified"&&result.at("chart_method")=="automatic_implicit_rate_chart"&&
              result.at("source_jet_rank")==2&&result.at("algebraic_coordinates")==2&&
              equal(context,result.at("determinant_at_anchor"),"4"),
              "the coupled cubic rate system did not verify its regular implicit analytic chart");
        const auto& proof=result.at("chart_certificate");
        check(proof.at("implicit_rate_coordinates")==json({"v","w"})&&
              proof.at("residual_certificates").size()==3&&proof.at("rate_equation_indices")==json({1,2}),
              "implicit rate chart omitted source-row selection or a redundant source residual certificate");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",{"v^3+v+w^3+w-x^2-y^2-1"},
            {"x","v","y","w"},{{"jet_columns",2},{"initial_jet",{"1","1","0","0"}}});
        check(result.at("outcome")=="verified"&&
              result.at("chart_method")=="automatic_free_implicit_rate_chart"&&
              result.at("source_jet_rank")==1&&result.at("free_chart_rate_count")==1,
              "a rank-one implicit rate graph did not retain a verified freely chosen rate law");
        const auto& chosen=result.at("chart_certificate").at("chosen_constant_free_rates");
        check(chosen.front().at("coordinate")=="w"&&equal(context,chosen.front().at("rate"),"0"),
              "the rank-one implicit rate graph lost the selected constant free-rate derivative");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",
            {"a^3+a-x^2-v^2-1","w^3+w-y^2+a-1"},{"x","v","a","y","w","b"},
            {{"jet_columns",3},{"initial_jet",{"1","0","1","0","0","0"}}});
        check(result.at("outcome")=="verified"&&result.at("chart_method")=="automatic_implicit_rate_chart"&&
              result.at("chart_certificate").at("highest_rate_orders")==json({2,1})&&
              result.at("chart_certificate").at("implicit_rate_coordinates")==json({"a","w"}),
              "the mixed-order implicit rate chart did not verify the contact chain and higher anchor jets");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",
            {"v^3+v-x^2-y^2-1","w^3+w-x-v+2","y"},{"x","v","y","w"},
            {{"jet_columns",2},{"initial_jet",{"1","1","0","0"}}});
        check(result.at("outcome")!="verified",
              "a locally invertible minor hid an incompatible unselected source residual");
    }
    {
        ScalarContext context;
        const auto regularized=run(context,"dae_analytic_lift",{"(v^3+v-x^2-1)^2"},{"x","v"},
            {{"jet_columns",2},{"initial_jet",{"1","1"}}});
        check(regularized.at("outcome")=="verified"&&regularized.at("source_jet_rank")==0&&
              regularized.at("chart_method")=="automatic_regularized_implicit_rate_chart"&&
              regularized.at("regularized_branch_count")==1&&
              equal(context,regularized.at("determinant_at_anchor"),"-4"),
              "a nonreduced cubic rate had no verified implicit lift at its singular source jet");
        const auto& proof=regularized.at("chart_certificate").at("singular_rate_regularization");
        check(proof.at("factorizations").front().at("factors").front().at("multiplicity")==2&&
              proof.at("verified_branches").front().at("certificate").at("residual_certificates").size()==1,
              "repeated-rate regularization lost the factor powers or original source identity");
    }
    {
        ScalarContext context;
        const auto intersecting=run(context,"dae_analytic_lift",
            {"(v^3+v-x^2-1)*(v^3+v-2*x^2)"},{"x","v"},{{"jet_columns",2},{"initial_jet",{"1","1"}}});
        check(intersecting.at("outcome")=="verified"&&intersecting.at("source_jet_rank")==0&&
              intersecting.at("regularized_branch_count")==2,
              "intersecting cubic rate components were not independently certified");
        const auto& proof=intersecting.at("chart_certificate").at("singular_rate_regularization");
        const auto& branches=proof.at("verified_branches");
        check(branches.at(0).at("chart_rates").at(1)!=branches.at(1).at("chart_rates").at(1)&&
              proof.at("tested_factor_assignments")==2,
              "the intersecting charts lost the two different continuation laws");
        const auto prescribed=run(context,"dae_analytic_lift",
            {"(v^3+v-x^2-1)*(v^3+v-2*x^2)"},{"x","v","a"},{{"jet_columns",3},{"initial_jet",{"1","1","1"}}});
        check(prescribed.at("outcome")=="verified"&&prescribed.at("regularized_branch_count")==1,
              "the supplied acceleration did not separate the intersecting rate branches");
        const auto inadmissible=run(context,"dae_analytic_lift",
            {"(v^3+v-x^2-1)*(v^3+v-2*x^2)"},{"x","v","a"},{{"jet_columns",3},{"initial_jet",{"1","1","2"}}});
        check(inadmissible.at("outcome")=="initial_jet_mismatch"&&
              inadmissible.at("chart_certificate").at("singular_rate_regularization").at("excluded_branches").size()==2,
              "an acceleration inconsistent with both regularized branches lacked exact exclusion witnesses");
    }
    {
        ScalarContext context;
        const auto regularized=run(context,"dae_analytic_lift",
            {"w^3+w-y^2-1+(v^3+v-x^2-1)^2","w^3+w-y^2-1-(v^3+v-x^2-1)^2"},
            {"x","v","y","w"},{{"jet_columns",2},{"initial_jet",{"1","1","1","1"}}});
        check(regularized.at("outcome")=="verified"&&regularized.at("source_jet_rank")==1&&
              regularized.at("regularized_branch_count")==1&&regularized.at("algebraic_coordinates")==2,
              "verified ideal combinations did not expose hidden nonreduced rate equations");
        const auto& proof=regularized.at("chart_certificate").at("singular_rate_regularization");
        check(proof.at("method")=="verified_ideal_basis_factorization"&&
              proof.at("ideal_membership_certificates").size()==2&&
              proof.at("verified_branches").front().at("certificate").at("residual_certificates").size()==2,
              "basis regularization did not preserve the membership witnesses or original source checks");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",{"x^2+x-v^2"},{"x","v"},
            {{"jet_columns",2},{"initial_jet",{"0","0"}}});
        check(result.at("outcome")=="verified"&&result.at("source_jet_rank")==0&&
              result.at("chart_method")=="automatic_implicit_state_graph_with_removable_contact"&&
              result.at("stationary_alternative_verified")==1,
              "a nonlinear implicit state graph did not recover a distinct moving cusp branch");
        const auto& certificate=result.at("chart_certificate");
        const auto& contact=certificate.at("removable_contact");
        check(contact.at("dependent_coordinates")==json({"x"})&&
              contact.at("original_velocity_determinant_at_anchor")=="0"&&
              contact.at("accelerations_at_anchor")==json({"1/2"})&&
              contact.at("reduced_acceleration_denominators")==json({"1"})&&
              certificate.at("stationary_alternative").at("outcome")=="verified",
              "the cusp cert omitted its exact cancellation or its separately verified stationary branch");
    }
    {
        ScalarContext context;
        const auto result=run(context,"dae_analytic_lift",{"x^2+x-v^2","w-v"},
            {"x","v","a","y","w","b"},{{"jet_columns",3},{"initial_jet",{"0","0","1/2","2","0","1/2"}}});
        check(result.at("outcome")=="verified"&&
              result.at("chart_method")=="automatic_implicit_state_graph_with_removable_contact"&&
              result.at("stationary_alternative_verified")==0&&
              result.at("chart_certificate").at("removable_contact").at("accelerations_at_anchor")==json({"1/2","1/2"}),
              "coupled contact cancellation did not recover both exact prescribed accelerations");
        ScalarContext incompatibleContext;
        const auto incompatible=run(incompatibleContext,"dae_analytic_lift",{"x^2+x-v^2","w-v"},
            {"x","v","a","y","w","b"},{{"jet_columns",3},{"initial_jet",{"0","0","1/2","2","0","0"}}});
        check(incompatible.at("outcome")!="verified",
              "implicit state contact incorrectly certified an incompatible higher jet");
    }
    {
        ScalarContext context;
        const auto clocked=run(context,"dae_analytic_lift",{"x^2+x-(1+t)*v^2"},{"x","v"},
            {{"jet_columns",2},{"time","t"},{"time_initial","1"},{"initial_jet",{"0","0"}}});
        check(clocked.at("outcome")=="verified"&&
              clocked.at("chart_method")=="automatic_implicit_state_graph_with_removable_contact"&&
              clocked.at("chart_certificate").at("removable_contact").at("accelerations_at_anchor")==json({"1/4"})&&
              clocked.at("stationary_alternative_verified")==1,
              "implicit contact regularization lost the exact clock derivative");
        ScalarContext poleContext;
        const auto pole=run(poleContext,"dae_analytic_lift",{"x^2+x-v^3"},{"x","v"},
            {{"jet_columns",2},{"initial_jet",{"0","0"}}});
        check(pole.at("outcome")=="verified"&&pole.at("chart_method")=="automatic_stationary_lift"&&
              !pole.at("chart_certificate").contains("removable_contact"),
              "a nonremovable contact pole was accepted as an analytic moving branch");
    }
#endif
}
