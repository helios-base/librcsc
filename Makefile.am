
ACLOCAL_AMFLAGS=-I m4

SUBDIRS = rcsc example src

bin_SCRIPTS = librcsc-config librcscenv

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = librcsc.pc

LIBTOOL_DEPS = @LIBTOOL_DEPS@
libtool: $(LIBTOOL_DEPS)
	$(SHELL) ./config.status --recheck

# doc: generates the API documents in doc. Without Doxygen, it fails with a message.
# doc is a directory made by doxygen, so the targets are phony.
# (docs/plan/2026-12-16-00_cxx20-migration.md D23)
.PHONY: doc clean-doc

doc:
	@if test -n "$(DOXYGEN)"; then \
	  echo "$(DOXYGEN) Doxyfile"; \
	  $(DOXYGEN) Doxyfile; \
	else \
	  echo "doxygen was not found by configure. Install Doxygen, and run configure again." >&2; \
	  exit 1; \
	fi

clean-doc:
	-rm -rf doc

distclean-local:
	-rm -rf doc

EXTRA_DIST = \
	bootstrap \
	librcsc.pc.in \
	librcsc.spec.in \
	librcsc-config.in \
	librcscenv.in \
	Doxyfile.in \
	NEWS.en

CLEANFILES = *~
