interface HasEnergy {
    real energy(real p);
}

interface HasJacobian {
    real jacobian(real p);
}

abstract class Model {
    protected real gain;

    constructor(real g) : gain(g) {
        assert(g > 0.0);
    }

    public abstract real rhs(real p);

    public virtual real energy(real p) {
        return 0.5*this.gain*p*p;
    }

    public real euler_step(real p, real dt) {
        return p + dt*this.rhs(p);
    }
}

class RelaxationModel extends Model implements HasEnergy {
    constructor(real g) : super(g) {}

    public override real rhs(real p) {
        return -this.gain*p;
    }
}

class QuadraticModel extends Model implements HasEnergy, HasJacobian {
    private real offset;

    constructor(real g, real shift) : super(g), offset(shift) {}

    public override real rhs(real p) {
        return this.gain*p*p - this.offset;
    }

    public override real energy(real p) {
        return super.energy(p) + this.offset;
    }

    public real jacobian(real p) {
        return 2.0*this.gain*p;
    }
}

class LiftedQuadraticModel extends QuadraticModel {
    constructor(real g, real shift) : super(g, shift) {}

    public override real rhs(real p) {
        return super.rhs(p) + 1.0;
    }
}

function Model choose_model(boolean quadratic) {
    if (quadratic) {
        return QuadraticModel(0.5, 0.5);
    }
    return RelaxationModel(2.0);
}

function real advance(Model model, real p, real dt) {
    return model.euler_step(p, dt);
}

function real energy_at(HasEnergy model, real p) {
    return model.energy(p);
}

function real jacobian_at(HasJacobian model, real p) {
    return model.jacobian(p);
}

RelaxationModel linear = RelaxationModel(2.0);
QuadraticModel nonlinear = QuadraticModel(0.5, 0.5);
LiftedQuadraticModel lifted = LiftedQuadraticModel(0.5, 0.5);
assert(advance(linear, 3.0, 0.25) == 1.5);
assert(advance(nonlinear, 3.0, 0.25) == 4.0);
assert(advance(lifted, 3.0, 0.25) == 4.25);
assert(energy_at(linear, 3.0) == 9.0);
assert(energy_at(nonlinear, 3.0) == 2.75);
assert(jacobian_at(nonlinear, 3.0) == 3.0);
assert(jacobian_at(lifted, 3.0) == 3.0);

boolean use_quadratic = true;
Model active = choose_model(use_quadratic);
Model previous = active;
active = linear;
assert(active.rhs(3.0) == -6.0);
assert(previous.rhs(3.0) == 4.0);

% A collection typed from a base-class object keeps both concrete implementations.
record model_list = sequence("list", active);
model_list = seq_push(model_list, nonlinear);
model_list = seq_push(model_list, linear);
assert(seq_get(model_list, 1).rhs(3.0) == 4.0);
assert(seq_get(model_list, 2).rhs(3.0) == -6.0);

display("One Euler step, relaxation and quadratic:", advance(linear, 3.0, 0.25), advance(nonlinear, 3.0, 0.25));
display("Quadratic model energy and Jacobian:", energy_at(nonlinear, 3.0), jacobian_at(nonlinear, 3.0));
