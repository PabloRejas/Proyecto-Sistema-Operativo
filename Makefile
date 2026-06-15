.PHONY: all debug release test clean

define run-make =
make $(1) -C cpu
make $(1) -C io
make $(1) -C kernel_memory
make $(1) -C kernel_scheduler
make $(1) -C memory_stick
make $(1) -C swap
endef

all:
	$(run-make)

debug:
	$(call run-make,debug)

release:
	$(call run-make,release)

test:
	$(call run-make,test)

clean:
	$(call run-make,clean)
