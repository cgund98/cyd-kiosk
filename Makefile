.PHONY: docs
docs:
	@mdbook build docs

.PHONY: docs-serve
docs-serve:
	@mdbook serve docs --open

.PHONY: docs-check
docs-check:
	@bash scripts/check-doc-links.sh
