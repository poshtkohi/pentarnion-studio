% Typed observations and a rooted experimental hierarchy
% One flags a missing cell. A measurement of zero remains a valid value.

record measurement = table_column("real", [2.5; 0; 4.75], [0; 1; 0]);
record labels = table_column("string", ("north", "south", "west"));
record ids = table_column("integer", (9007199254740993, 9223372036854775807, -5));
record enabled = table_column("boolean", (true, false, true));
record basis_values = table_column("pentarnion", [1+i; 2+j; 3+k]);
record observations = table_create(options(measurement=measurement, site=labels,
    identifier=ids, active=enabled, coefficient=basis_values));
assert(observations.rows == 3 && observations.columns == 5);

record absent = table_get(observations, "measurement", 2);
record exact_id = table_get(observations, "identifier", 2);
record active_probe = table_get(observations, "active", 1);
record coefficient = table_get(observations, "coefficient", 2);
assert(absent.missing && !exact_id.missing);
assert(exact_id.integer_value == 9223372036854775807);
assert(active_probe.boolean_value && coefficient.pentarnion_value == 2+j);

record reviewed = table_set(observations, "measurement", 2, 0.0);
record zero = table_get(reviewed, "measurement", 2);
assert(!zero.missing && zero.real_value == 0.0);
record still_absent = table_get(observations, "measurement", 2);
assert(still_absent.missing);

record repeated = table_rows(reviewed, [3; 1; 3]);
record repeated_site = table_get(repeated, "site", 3);
assert(repeated.rows == 3 && repeated_site.text_value == "west");
display("Exact archived observation ID:", exact_id.integer_value);

% Node 1 is the root. Each remaining node names its parent by ID.
record hierarchy = tree_create([0; 1; 1; 2], [10; 20; 30; 40]);
assert(tree_children(hierarchy, 1) == [2; 3]);
assert(tree_subtree(hierarchy, 1) == [1; 2; 4; 3]);
assert(tree_parent(hierarchy, 4) == 2);

record relabeled = tree_set_parent(hierarchy, 4, 3);
relabeled = tree_add(relabeled, 3, 55);
relabeled = tree_set_value(relabeled, 4, 44);
assert(tree_value(hierarchy, 4) == 40 && tree_value(relabeled, 4) == 44);
assert(tree_subtree(relabeled, 3) == [3; 4; 5]);
display("Revised third subtree:", tree_subtree(relabeled, 3));
display("Table and hierarchy checks passed.");
