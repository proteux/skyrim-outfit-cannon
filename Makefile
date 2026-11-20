# Build Outfit Cannon.
# make / make live   copies into Skyrim Data (quit Skyrim first)
# make staging       copies into the Vortex mod folder
# make package       writes dist/OutfitCannon-<version>.zip
SHELL := bash
.SHELLFLAGS := -eu -o pipefail -c
.PHONY: all staging live package test uninstall-staging uninstall-live esp

all: live

staging:
	bash build.sh staging

live:
	bash build.sh live

package:
	bash build.sh package

test:
	bash build.sh test

esp:
	bash build.sh esp

uninstall-staging:
	bash build.sh uninstall-staging

uninstall-live:
	bash build.sh uninstall-live
