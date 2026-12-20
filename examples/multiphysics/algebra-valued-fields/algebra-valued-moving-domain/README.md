# Quaternion transport in a stretching domain

Open [project.pprj](project.pprj) in Pentarnion Studio, select [algebra-valued-moving-domain.p](algebra-valued-moving-domain.p) and choose **Run File**.

The initial field is the quaternion $1-2i+0.5j+0.25k$. The sheet stretches in x while a relative velocity of 0.12 m/s carries the field towards the right edge. Diffusion and advection act independently on the four real coordinates in the order $1,i,j,k$.

There is no net flux through the moving boundary. The integral of the i coordinate therefore remains −2. At 1 s the volume has grown from 1 to 1.25 m³, giving a mean i coordinate of −1.6. The first panel resolves its spatial variation, and the second shows that mean.

Set the relative velocity to zero to observe uniform dilution. The transport operator is linear in each coordinate. No quaternion products or basis changes enter the evolution.
