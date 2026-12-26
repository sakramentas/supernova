# The installable package.

PYTHON ?= $(DEPS)/venv/bin/python

.PHONY: package
package: device ## Build the installable package, build/supernova.zip
	tools/build/check-processor.sh $(addprefix build/device/,host.exe engine.elf media.elf)
	$(MAKE) stage
	$(PYTHON) tools/build/package.py build/supernova.zip
