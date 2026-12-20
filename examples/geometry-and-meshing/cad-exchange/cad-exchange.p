% Export each representation only if its filename is free.
record part=cadextrude(cadellipse(0,0,1,0.5),0,0,1);
if (!fs.exists("oval-part.brep")) {
    cadwrite(part,"oval-part.brep");
}
if (!fs.exists("oval-part.step")) {
    cadwrite(part,"oval-part.step");
}

% A BREP stores the shape for reuse. STEP exchanges geometry with other CAD tools.
record restored=cadread("oval-part.brep");
record exchanged=cadread("oval-part.step");
assert(abs(restored.volume-part.volume)<1e-7);
assert(abs(exchanged.volume-part.volume)<1e-5);
display("Original, BREP and STEP volumes",part.volume,restored.volume,exchanged.volume);

% A VTK unstructured grid stores the discretisation for visualisation.
record discretised=cadmesh(restored,0.2);
if (!fs.exists("oval-part.vtk")) {
    cadmeshwrite(discretised,"oval-part.vtk");
}
assert(fs.is_file("oval-part.vtk"));
display("Mesh cells",discretised.cell_count);
figure(1);
clf();
cadplot(discretised);
title("Mesh of the reloaded part");
