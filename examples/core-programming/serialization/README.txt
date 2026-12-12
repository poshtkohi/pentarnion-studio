SERIALIZATION

Open project.pprj and run either script.

  records-and-arrays.p round-trips a typed record, an exact 64-bit integer,
  a matrix, and a Pentarnion through JSON text and an in-memory binary buffer.

  class-checkpoint.p saves a derived value class in both formats. It restores
  the same derived state and calls its virtual method through a base view.
  The example writes its checkpoints under results/serialization.

See Serialization under Core Programming in Help for supported values,
prototypes, and the file format.
