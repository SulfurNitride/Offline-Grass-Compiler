# SSE NIF node runtime-semantics experiment

## Question

How do Skyrim 1.6.1170's range/damage, switch, billboard, value, ordered, and
multibound node fields affect active children, world transforms, culling, and
collision-scene membership?

## Confirmed starting point

F-086 closes the seven canonical-SSE serialized suffix layouts and their
reference roles. It does not establish runtime behavior. In particular,
`NiSwitchNode::index` is not a block reference and `multiBoundRef` is not a
NiAVObject child edge.

## Smallest distinguishing fixtures

Create project-authored NIFs that differ in exactly one raw field while keeping
identical child arrays and geometry:

1. two switch indices and both defined flag values;
2. two range `current` values with distinguishable children;
3. billboard versus ordinary-node transforms under a rotated camera;
4. one nullable and one bounded multibound with distinguishable children; and
5. value/ordered fields changed independently.

For each fixture, capture loaded type links, selected/visible child identity,
world transform, and collision attachment across repeated clean processes.
Record pre/post hashes and keep rendering, collision presence, and query results
as separate observations.

## Stop conditions

Do not infer active-child pruning from serialized field names, treat the
multibound auxiliary reference as scene parentage, or promote relational graph
readiness to collision readiness. Any field whose distinguishing fixture does
not change an observed result remains **Unknown**.
