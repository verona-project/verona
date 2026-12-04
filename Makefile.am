# The seed runs the root manifest; Make owns orchestration, never compiler policy.
VERONA_SEED = @VERONA_SEED@
VERONA = $(abs_top_builddir)/build/compiler/verona
VERONA_FORMATTER = $(abs_top_builddir)/build/formatter/verona-formatter
VERONA_PROJECT = $(abs_top_builddir)/build/project/verona-project
VERONA_LLD_ARCHIVE = $(abs_top_builddir)/build/lld/libverona-lld.a

PYTHON ?= python3
LLVM_CONFIG = @LLVM_CONFIG@
VERONA_LLVM_LIBDIR = @LLVM_LIBDIR@
VERONA_LLVM_INCLUDEDIR = @LLVM_INCLUDEDIR@
VERONA_LLD_INCLUDE_DIR = @LLD_INCLUDE_DIR@
VERONA_LLD_LIBDIR = @LLD_LIBDIR@
VERONA_CORE_CLANG = @VERONA_CORE_CLANG@
VERONA_CORE_AR = @VERONA_CORE_AR@
VERONA_LINKER = @VERONA_LINKER@
VERONA_AR = @VERONA_AR@
SHLIB_EXT = @SHLIB_EXT@
CSV_DIAGNOSTIC_PLUGIN = $(abs_top_builddir)/build/plugins/libverona-csv-diagnostic-format.$(SHLIB_EXT)
CSV_DIAGNOSTIC_PLUGIN_INSTALLED = $(abs_top_builddir)/build/install/lib/libverona-csv-diagnostic-format.$(SHLIB_EXT)

-include $(top_srcdir)/settings.mk

# Preserve any caller-supplied paths while ensuring the configured LLVM shared
# library is found by both the compiler and executables produced during tests.
LIBRARY_PATH := $(abs_top_builddir)/build/lld:$(VERONA_LLD_LIBDIR):$(VERONA_LLVM_LIBDIR)$(if $(LIBRARY_PATH),:$(LIBRARY_PATH))
LD_LIBRARY_PATH := $(VERONA_LLVM_LIBDIR)$(if $(LD_LIBRARY_PATH),:$(LD_LIBRARY_PATH))
DYLD_LIBRARY_PATH := $(VERONA_LLVM_LIBDIR)$(if $(DYLD_LIBRARY_PATH),:$(DYLD_LIBRARY_PATH))
LLD_LIBDIR = $(VERONA_LLD_LIBDIR)
VERONA_LLD_LIBRARY_PATH = $(abs_top_builddir)/build/lld
VERONA_LLVM_LIBRARY_PATH = $(VERONA_LLVM_LIBDIR)
export LLVM_CONFIG LLD_LIBDIR VERONA_LLD_LIBRARY_PATH VERONA_LLVM_LIBRARY_PATH VERONA_CORE_CLANG VERONA_CORE_AR VERONA_LINKER VERONA_AR
export LIBRARY_PATH LD_LIBRARY_PATH DYLD_LIBRARY_PATH

verona_srcdir = $(shell cd $(top_srcdir) && pwd -P)
if STATIC_LLVM
llvm_linker = $(verona_srcdir)/scripts/link-static-llvm.sh
llvm_link_env = VERONA_LLVM_CLANG="$(VERONA_CORE_CLANG)" VERONA_CORE_CLANG="$(llvm_linker)" VERONA_LINKER="$(llvm_linker)"
endif
verona_sources = $(shell find $(verona_srcdir)/src $(verona_srcdir)/projects/base/src $(verona_srcdir)/projects/foundation/src $(verona_srcdir)/projects/libc/src $(verona_srcdir)/projects/llvm/src -type f -name '*.vrn' -print)
compiler_test_sources = $(shell find $(verona_srcdir)/tests $(verona_srcdir)/projects/testing/src -type f \( -name '*.vrn' -o -name '*.py' -o -name '*.json' \) -print)

EXTRA_DIST = \
	AGENTS.md flake.nix flake.lock license readme.md settings.mk verona.build \
	docs assets scripts src tests projects

.PHONY: help build formatter project compiler-tests check test test-python test-verona csv-diagnostic-plugin install-csv-diagnostic-plugin

help:
	@printf '%s\n' 'Verona self-hosted compiler commands:'
	@printf '%s\n' '  ./configure --with-seed=/path/to/verona  Configure a build'
	@printf '%s\n' '  make build                           Build compiler and root tools'
	@printf '%s\n' '  make check                           Run Python and Verona test suites'
	@printf '%s\n' '  make install                         Install verona, formatter, and project tool'

all-local: build

build: $(VERONA) $(VERONA_FORMATTER) $(VERONA_PROJECT)

# Build-time archiving bundles the bridge object; compiler runtime archive
# creation uses LLVM's ArchiveWriter API inside this bridge.
$(VERONA_LLD_ARCHIVE): $(verona_srcdir)/src/lld-bridge.cpp
	@$(MKDIR_P) $(@D)
	$(CXX) -std=c++17 -I$(VERONA_LLD_INCLUDE_DIR) -I$(VERONA_LLVM_INCLUDEDIR) -c $< -o $(@D)/lld-bridge.o
	$(VERONA_CORE_AR) rcs $@ $(@D)/lld-bridge.o

$(VERONA): Makefile $(llvm_linker) $(VERONA_LLD_ARCHIVE) $(verona_srcdir)/verona.build $(verona_sources)
	@$(MKDIR_P) $(@D)
	cd $(verona_srcdir) && $(llvm_link_env) $(VERONA_SEED) build verona $(@D)

$(VERONA_FORMATTER): $(VERONA) $(verona_srcdir)/verona.build $(verona_sources)
	@$(MKDIR_P) $(@D)
	cd $(verona_srcdir) && $(VERONA) build verona-formatter $(@D)

$(VERONA_PROJECT): $(VERONA) $(verona_srcdir)/verona.build $(verona_sources)
	@$(MKDIR_P) $(@D)
	cd $(verona_srcdir) && $(VERONA) build verona-project $(@D)

formatter: $(VERONA_FORMATTER)
project: $(VERONA_PROJECT)

compiler-tests: $(VERONA) $(verona_srcdir)/verona.build $(verona_sources) $(compiler_test_sources)
	@$(MKDIR_P) $(abs_top_builddir)/build/compiler-tests
	cd $(verona_srcdir) && $(llvm_link_env) $(VERONA) build compiler-tests $(abs_top_builddir)/build/compiler-tests

test-python: $(VERONA) $(VERONA_PROJECT) install-csv-diagnostic-plugin
	cd $(verona_srcdir) && VERONA_REFERENCE=$(VERONA_SEED) $(PYTHON) tests/test_core.py $(VERONA)
	cd $(verona_srcdir) && $(PYTHON) tests/shared_suite.py $(VERONA)
	cd $(verona_srcdir) && $(PYTHON) tests/test_project.py $(VERONA_PROJECT)

$(CSV_DIAGNOSTIC_PLUGIN): $(VERONA) $(verona_srcdir)/projects/csv-diagnostic-format/verona.build $(verona_srcdir)/projects/csv-diagnostic-format/src/csv-diagnostic-format.vrn $(verona_sources)
	@$(MKDIR_P) $(@D)
	cd $(verona_srcdir)/projects/csv-diagnostic-format && $(VERONA) build verona-csv-diagnostic-format $(abs_top_builddir)/build/plugins

csv-diagnostic-plugin: $(CSV_DIAGNOSTIC_PLUGIN)

$(CSV_DIAGNOSTIC_PLUGIN_INSTALLED): $(CSV_DIAGNOSTIC_PLUGIN)
	@$(MKDIR_P) $(@D)
	$(INSTALL_DATA) $< $@

install-csv-diagnostic-plugin: $(CSV_DIAGNOSTIC_PLUGIN_INSTALLED)

test-verona: compiler-tests
	$(abs_top_builddir)/build/compiler-tests/compiler-tests

check: test-python test-verona
test: check

install-exec-local: build csv-diagnostic-plugin
	$(MKDIR_P) '$(DESTDIR)$(bindir)'
	$(MKDIR_P) '$(DESTDIR)$(libdir)'
	$(INSTALL_PROGRAM) $(VERONA) '$(DESTDIR)$(bindir)/verona'
	$(INSTALL_PROGRAM) $(VERONA_FORMATTER) '$(DESTDIR)$(bindir)/verona-formatter'
	$(INSTALL_PROGRAM) $(VERONA_PROJECT) '$(DESTDIR)$(bindir)/verona-project'
	$(INSTALL_DATA) $(CSV_DIAGNOSTIC_PLUGIN) '$(DESTDIR)$(libdir)/libverona-csv-diagnostic-format.$(SHLIB_EXT)'

uninstall-local:
	$(RM) '$(DESTDIR)$(bindir)/verona' '$(DESTDIR)$(bindir)/verona-formatter' '$(DESTDIR)$(bindir)/verona-project'
	$(RM) '$(DESTDIR)$(libdir)/libverona-csv-diagnostic-format.$(SHLIB_EXT)'

clean-local:
	$(RM) $(VERONA) $(VERONA_FORMATTER) $(VERONA_PROJECT)
	$(RM) $(CSV_DIAGNOSTIC_PLUGIN) $(CSV_DIAGNOSTIC_PLUGIN_INSTALLED)
	$(RM) $(abs_top_builddir)/build/compiler-tests/compiler-tests

format:
	for x in `ls src/.`; do \
		$(VERONA_FORMATTER) --width 80 -- src/$$x > src/$$x.tmp; \
		mv -v src/$$x.tmp src/$$x; \
	done
