# Self-hosted Flecha compiler

The self-hosted compiler is developed in this repository under `selfhost/`.
The `selfhosting` branch is its main, long-lived development and integration
branch. The compiler package lives in `selfhost/flecha/`.

The C++ compiler remains the bootstrap and reference implementation while the
self-hosted compiler is developed. Work proceeds in small, validated milestones,
starting with source handling and tokenization.

## Release boundary

The self-hosted compiler's first release must be part of **Flecha v1.0.0**:

- It must not ship as a released compiler before v1.0.0.
- Self-hosting must not be deferred to a release after v1.0.0.
- If the self-hosted compiler is not ready, Flecha v1.0.0 is not ready.

Development milestones and commits on `selfhosting` are not releases. Earlier
Flecha releases can continue using the C++ compiler while this work progresses.

Readiness follows the [project vision](../docs/vision.md#what-flecha-10-means),
including successful self-compilation, reproducible or demonstrably equivalent
bootstrap stages, the complete language and library test suites passing through
the self-hosted toolchain, and the stated performance goals.

The `selfhosting` branch does not replace the production `release` branch.
Final integration, review, validation, promotion, and tagging follow the
[contribution and release workflow](../CONTRIBUTING.md).

## Human authorship

Self-hosted compiler, toolchain, and runtime code must be written by humans,
as required by the [human-authorship policy](../CONTRIBUTING.md#human-authorship-and-ai-assisted-contributions).
This applies to code under `selfhost/` as well as any related Flecha source.
