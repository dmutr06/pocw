# Usage: make <target> [server|cli|web]
# Without a component, the target runs for all of them.
COMPONENTS := server cli web
SELECTED := $(or $(filter $(COMPONENTS),$(MAKECMDGOALS)),$(COMPONENTS))

.PHONY: build test clean $(COMPONENTS)

build test clean:
	@for c in $(SELECTED); do $(MAKE) -C $$c $@ || exit 1; done

$(COMPONENTS):
	@:
