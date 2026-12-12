% Index UTF-8 labels, time intervals and experimental locations

record labels = trie_create();
labels = trie_insert(labels, "carbon");
labels = trie_insert(labels, "café");
labels = trie_insert(labels, "cat");
labels = trie_insert(labels, "silicon");
record first_two = trie_prefix(labels, "ca", 2);
assert(first_two.count == 2 && first_two.truncated);
assert(trie_key(first_two, 1) == "café");
assert(trie_key(first_two, 2) == "carbon");
record revised_labels = trie_remove(labels, "cat");
assert(!trie_contains(revised_labels, "cat") && trie_contains(labels, "cat"));
display("First prefix match:", trie_key(first_two, 1));

% Closed time windows include both boundaries. Updates preserve existing IDs.
record windows = interval_index([1,3; 2,8; 5,5; 9,10]);
assert(interval_query(windows, 3) == [1; 2]);
assert(interval_query(windows, 5, 5) == [2; 3]);
windows = interval_remove(windows, 2);
windows = interval_insert(windows, 4, 7);
assert(windows.last_id == 5 && interval_query(windows, 5, 8) == [3; 5]);
assert(numel(interval_query(windows, 11)) == 0);

% Radius and nearest queries order ties by increasing point ID.
record points = spatial_index([0,0; 1,0; 0,1; 2,2]);
record nearest = spatial_nearest(points, [0,0], 3);
assert(nearest.ids == [1; 2; 3] && nearest.distances == [0; 1; 1]);
record disk = spatial_query(points, [0,0], 1);
assert(disk.ids == [1; 2; 3]);
assert(spatial_box(points, [0,0], [1,0]) == [1; 2]);
points = spatial_remove(points, 1);
points = spatial_insert(points, [0,0]);
record nearest_revised = spatial_nearest(points, [0,0]);
assert(points.last_id == 5 && nearest_revised.ids(1) == 5);

% Union-find merges connected probe groups without renumbering inputs.
record groups = disjoint_set(6);
groups = disjoint_union(groups, 1, 2);
groups = disjoint_union(groups, 3, 4);
groups = disjoint_union(groups, 3, 1);
assert(groups.components == 3 && disjoint_find(groups, 4) == 1);
assert(disjoint_connected(groups, 1, 4) && !disjoint_connected(groups, 1, 6));
assert(disjoint_groups(groups) == [1; 1; 1; 1; 5; 6]);
display("Probe group representatives:", disjoint_groups(groups));
display("Scientific index checks passed.");
