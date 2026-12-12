% A displacement is a value with horizontal and vertical components.
% Define arithmetic on the class using the same symbols as for built-in types.
class Displacement {
    private real east;
    private real north;

    constructor(real x, real y) : east(x), north(y) {}

    public Displacement operator+(Displacement other) {
        return Displacement(this.east + other.east, this.north + other.north);
    }

    public Displacement operator-() {
        return Displacement(-this.east, -this.north);
    }

    public Displacement operator*(real factor) {
        return Displacement(this.east*factor, this.north*factor);
    }

    public boolean operator==(Displacement other) {
        return this.east == other.east && this.north == other.north;
    }

    public real squared_length() {
        return this.east*this.east + this.north*this.north;
    }
}

Displacement morning = Displacement(1.0, 2.0);
Displacement afternoon = Displacement(2.0, -1.0);
Displacement journey = morning + afternoon*2.0;
assert(journey == Displacement(5.0, 0.0));
assert(journey + -journey == Displacement(0.0, 0.0));
assert(morning == Displacement(1.0, 2.0));
display("Squared length of the total displacement", journey.squared_length());
