# A Neumann problem with a prescribed mean

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [global-mean-constraint.p](global-mean-constraint.p).

A bar occupies $0\leq x\leq 2$ and $0\leq y\leq1$ with unit depth. Opposite end derivatives fix the slope of the solution. Its vertical offset is still free. Supply the missing information by prescribing the spatial average.

## A single unknown for the whole bar

The weak equation represents $-\Delta u+\lambda=3$ with outward normal derivatives $-1$ on the left, $+1$ on the right and zero elsewhere. The constant test function shows that the two end contributions cancel and $\lambda=3$.

The scalar `lambda` is declared with `location="global"`. Its equation enforces

$$
\int_\Omega (u-\bar{u})\,d\Omega = 0.
$$

The mean of $x$ on this domain is one. Consequently the exact field for mean one is $x$, and for mean two it is $1+x$.

## What to check

Both computed profiles have slope one. The left panel shows the field for mean two and the right panel shows the shift between the two profiles. The script checks both fields against their exact solutions, the multiplier against three and the second integral against four.
