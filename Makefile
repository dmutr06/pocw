# Usage: make <target> [server|cli|web]
# Without a component, the target runs for all of them.
COMPONENTS := server cli web
SELECTED := $(or $(filter $(COMPONENTS),$(MAKECMDGOALS)),$(COMPONENTS))

.PHONY: build test clean format lint $(COMPONENTS)

build test clean format lint:
	@for c in $(SELECTED); do $(MAKE) -C $$c $@ || exit 1; done

$(COMPONENTS):
	@:
