# Design Writing Guardrail

## Scope and adoption in phu-sequential

This guardrail applies to design and architecture documents in `docs/architecture/`.
Its rules apply to new and edited design text. Existing text does not require a retroactive rewrite.
The specification owns behavior. Design documents own architecture; see [doc-ownership.md](doc-ownership.md).

## Purpose

Design guides human and AI implementers from specification to implementation.
It states the constraints needed to manage risk without prescribing incidental code.
It makes specification concepts discoverable in the architecture.

## Vocabulary

**Implementation latitude** is a choice left to the implementer within stated specification and design constraints.

**Unresolved question** is a decision needed to establish required behavior or design constraints that the governing documents do not resolve.

## Module DWG1: Detail

DWG1.1: A design states component responsibilities, boundaries, relationships, and required data or control flow.
DWG1.2: A design states detail needed to remove a named risk to correctness, spec conformance, thread safety, state compatibility, or rework.
DWG1.3: A design states the invariant or constraint that addresses each named risk.
DWG1.4: A design leaves implementation mechanics open when they do not affect a requirement or design constraint.
DWG1.5: A design states implementation latitude and its constraints.
DWG1.6: A design uses a code-level blueprint only when its detail removes a named risk.

## Module DWG2: Traceability

DWG2.1: A design uses the specification's name for each concept that affects the architecture.
DWG2.2: Each named spec concept maps to a design section or module by name or explicit reference.
DWG2.3: A design names each component that realizes a concept when the implementation uses multiple components.
DWG2.4: A reference to a spec states its name and its `S-SEQ-<NN>` or `REQ-SEQ-<NN>` anchor.
DWG2.5: A design does not restate specification-owned requirements or code-owned declarations; see [doc-ownership.md](doc-ownership.md).
DWG2.6: Each cited anchor resolves to an existing section or requirement.

## Module DWG3: Clarification

DWG3.1: An implementation choice conforms to the specification and design constraints.
DWG3.2: An author stops and asks the user for clarification before proceeding when an unresolved question affects the design.
DWG3.3: An implementer stops and asks the user for clarification before proceeding when an unresolved question affects the implementation.
DWG3.4: No author or implementer resolves an unresolved question through an unstated assumption, default, or behavior.
DWG3.5: The specification takes precedence when a design conflicts with specified behavior.
DWG3.6: The design is reconciled with the specification before implementation proceeds.
DWG3.7: A resolution is recorded in its owning document; other documents reference it.

## Module DWG4: Code Examples

DWG4.1: Each code example has one label immediately before it: `Illustrative sketch`, `Design blueprint`, or `Source excerpt`.
DWG4.2: An illustrative sketch describes an idea and does not define a required API.
DWG4.3: A design blueprint states its required constraint, named risk, and relevant spec or design anchor.
DWG4.4: A source excerpt links to existing code and does not duplicate declarations or constants.
DWG4.5: Exact code declarations remain owned by source files; see [doc-ownership.md](doc-ownership.md).

## Module DWG5: Maintenance and Review

DWG5.1: A change to a design-owned responsibility, boundary, interface intent, algorithm, or data flow updates the design in the same change.
DWG5.2: A refactor that preserves the design does not add implementation details to the design document.
DWG5.3: A design document appears in `docs/README.md`; a module design also appears in `docs/module-map.md`.
DWG5.4: A design review checks traceability, conflicts, unresolved questions, risk-based detail, and code-block labels.

## Module DWG6: References

DWG6.1: A `DWGx.y` identifier anchors one rule. An identifier is never renumbered or reused.

## Enforcement

Design-writing rules require review; no design-specific linter exists.
The documentation ownership check has a separate scope; see [doc-ownership.md](doc-ownership.md#enforcement).
