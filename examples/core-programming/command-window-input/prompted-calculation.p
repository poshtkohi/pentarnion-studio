% Run the script and reply in the Command Window.
% Try a numeric reply of 1/2, then 0.5, followed by the label trial A.
real amplitude = input("Enter an amplitude: ");
string label = input("Enter a label: ", "s");
real squaredAmplitude = amplitude * amplitude;
display("Sample label", label);
display("Squared amplitude", squaredAmplitude);
