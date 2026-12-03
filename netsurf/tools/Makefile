# Tools

# testament rules

clean-testament:
	$(VQ)echo "   CLEAN: testament.h"
	$(Q)$(RM) $(OBJROOT)/testament.h
CLEANS += clean-testament

.PHONY: testament

# TODO: Ideally, we would merge the SBOMs properly and have details
# TODO: of our libraries. For now, we just concatenate any we find.
testament $(OBJROOT)/testament.h:
ifneq ($(GCCSDK_INSTALL_CROSSBIN)-$(GCCSDK_INSTALL_ENV),-)
	$(Q)echo -n >$(OBJROOT)/sbom
  ifneq ($(wildcard $(GCCSDK_INSTALL_CROSSBIN)/../*.sbom),)
	$(Q)cat $(wildcard $(GCCSDK_INSTALL_CROSSBIN)/../*.sbom) >>$(OBJROOT)/sbom
  endif
  ifneq ($(wildcard $(GCCSDK_INSTALL_ENV)/*.sbom),)
	$(Q)cat $(wildcard $(GCCSDK_INSTALL_ENV)/*.sbom) >>$(OBJROOT)/sbom
  endif
endif
	$(Q)$(PERL) tools/git-testament.pl $(CURDIR) $(OBJROOT)/testament.h


# libpng is needed by the image conversion tool.  Prefer pkg-config but
# fall back to the traditional -lpng flag on systems without it.
BUILD_LIBPNG_CFLAGS ?= $(shell $(HOST_PKG_CONFIG) --cflags libpng 2>/dev/null)
BUILD_LIBPNG_LDFLAGS ?= $(shell $(HOST_PKG_CONFIG) --libs libpng 2>/dev/null)
ifeq ($(strip $(BUILD_LIBPNG_LDFLAGS)),)
  BUILD_LIBPNG_LDFLAGS := -lpng
endif


# Build tool to convert file to compiled data
#
$(TOOLROOT)/xxd: tools/xxd.c | $(TOOLROOT)/created
	$(VQ)echo "BUILD CC: $@"
	$(Q)$(BUILD_CC) $(BUILD_CFLAGS) -o $@ $< $(BUILD_LDFLAGS)


# Build tool to filter messages
#
$(TOOLROOT)/split-messages: tools/split-messages.c | $(TOOLROOT)/created
	$(VQ)echo "BUILD CC: $@"
	$(Q)$(BUILD_CC) $(BUILD_CFLAGS) -I. -o $@ $< -lz $(BUILD_LDFLAGS)


# Build tool to convert image bitmaps to source code.
#
$(TOOLROOT)/convert_image: tools/convert_image.c | $(TOOLROOT)/created
	$(VQ)echo "BUILD CC: $@"
	$(Q)$(BUILD_CC) $(BUILD_CFLAGS) $(BUILD_LIBPNG_CFLAGS) -o $@ $< $(BUILD_LIBPNG_LDFLAGS) $(BUILD_LDFLAGS)


# Build tool to perform font conversion
#
$(TOOLROOT)/convert_font: tools/convert_font.c | $(TOOLROOT)/created
	$(VQ)echo "BUILD CC: $@"
	$(Q)$(BUILD_CC) $(BUILD_CFLAGS) -o $@ $< $(BUILD_LDFLAGS)

# idna
#
IDNA_UNICODE_MAJOR=11

tools/DerivedJoiningType.txt:
	curl -o $@ "https://www.unicode.org/Public/$(IDNA_UNICODE_MAJOR).0.0/ucd/extracted/DerivedJoiningType.txt"

tools/IdnaMappingTable.txt:
	curl -o $@ "https://www.unicode.org/Public/idna/$(IDNA_UNICODE_MAJOR).0.0/IdnaMappingTable.txt"

tools/idna-tables-properties.csv:
	curl -o $@ "https://www.iana.org/assignments/idna-tables-$(IDNA_UNICODE_MAJOR).0.0/idna-tables-properties.csv"

# the idna props header must be explicitly rebuilt
ifneq ($(filter $(MAKECMDGOALS),utils/idna_props.h),)
utils/idna_props.h: tools/DerivedJoiningType.txt tools/idna-tables-properties.csv
	$(VQ)echo "    IDNA: $@"
	$(Q)$(PERL) tools/idna-derived-props-gen.pl -o $@ -p tools/idna-tables-properties.csv -j tools/DerivedJoiningType.txt
endif
