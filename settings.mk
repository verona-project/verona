# Temporary in-tree package roots for bootstrap builds. Environment values can
# override these defaults when package setup is managed separately.
VERONA_SOURCE_DIR ?= $(abs_top_srcdir)/projects
VERONA_LIBRARY_DIR ?= $(abs_top_srcdir)/projects

export VERONA_SOURCE_DIR VERONA_LIBRARY_DIR
