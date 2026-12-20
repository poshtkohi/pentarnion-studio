# Voltage drop in a 3D conductor

A potential difference of 1 V drives current through a 2 mm conductor. A longitudinal cut shows the drop in potential from the terminal to ground.

## Run the model

Open [the project](project.pprj) in Pentarnion Studio. Select [the model](builder-conducting-block.p) and choose **Run File**. Check the values in the Command Window and compare the two panels.

## Try it in Model Builder

Increase `voltage` to 2. The centre should reach 1 V and the axial current density should double. Keep the geometry in millimetres and supply probe coordinates in metres. Apply the change and choose **Solve**. To run the edited script separately, choose **Send to Editor** and then **Run File**.

## Numerical check

The script checks the SI volume, the linear voltage drop, the axial current density from Ohm’s law and the net current balance.
