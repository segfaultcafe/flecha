# Flecha 0.5.0 planning

Status: planning target; this document describes proposed work, not shipped
features. The current toolchain version remains 0.4.2. No release date is set.

## Decoration-based behavioral contracts

Target an initial static verification feature based on
[Draft IFG 2026-0008](IFG/IFG_2026_0008.txt). People describe and review intended
behavior; a verifier checks implementations independently of their author,
including AI-generated implementations.

The proposed `@requires` and `@ensures` decorations express caller obligations
and return guarantees. Their arguments are typed symbolic predicates rather
than ordinary compile-time metadata. This requires compiler work beyond the
existing decoration and behavior facilities.

Unlike a runtime assertion, a verified contract checks all allowed inputs in
the supported model before execution. Contracts do not insert runtime checks
or introduce implicit crash effects.

### Initial scope

- Loop-free functions with Boolean and fixed-width integer values, local
  assignments, conditionals, returns, and acyclic verified direct calls.
- Predicate typing and binding, entry-value parameter semantics, and a
  contextual postcondition result.
- Arithmetic matching Flecha's existing wrapping integer semantics.
- Verification of annotated bodies and preconditions at their call sites,
  including calls from unannotated code.
- Source diagnostics distinguishing counterexamples, inconclusive checks,
  invalid predicates, and unsupported verification constructs.
- Explicit rejection of boundaries that would silently erase obligations.

### Delivery sequence

1. Settle and accept the IFG's source interface and enforcement rules.
2. Implement symbolic decoration arguments and contract-aware typing.
3. Define the scalar verification model and generate proof obligations.
4. Integrate a solver and normal compilation/analyzer enforcement.
5. Deliver regression examples, editor support, and reference documentation.

Acceptance requires a correct maximum function to verify, an incorrect version
to fail, wrapping arithmetic to yield correct boundary counterexamples, and
callers to establish preconditions. Unsupported code and inconclusive checks
must never be reported as verified. Existing unannotated programs retain their
behavior. See the IFG for the full acceptance cases and trusted boundary.

### Follow-up scope

Runtime assertions and checked public wrappers, methods and interfaces, loops,
collection invariants, unsafe proofs, async verification, and verification of
compiler backends remain follow-up work. This first feature establishes
contracts over a supported model; it does not prove emitted executable bytes
correct.

The IFG remains Draft with Implementation: Not Started. This is a candidate
feature for 0.5.0, not yet a release blocker. This plan must be updated as design
and implementation evidence establish the final release scope.
