% Catch an application error and keep other diagnostics visible.
function real period(real angular_frequency) {
    if (angular_frequency <= 0.0) {
        throw error("InvalidFrequency", "Angular frequency must be positive.");
    }
    return 2.0*acos(-1.0)/angular_frequency;
}

try {
    try {
        period(0.0);
    } catch (error cause) {
        % Only this handler needs to inspect the diagnostic.
        assert(cause.code == "InvalidFrequency");
        throw;
    }
} catch (error cause) {
    assert(cause.code == "InvalidFrequency");
    assert(cause.message == "Angular frequency must be positive.");
    display("Recovered from", cause.code);
}

assert(abs(period(2.0) - acos(-1.0)) < 1.0e-12);
