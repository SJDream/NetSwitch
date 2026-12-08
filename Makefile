# All project inputs resolve within this checkout.
PYTHON := /usr/bin/python3
CLANG := /usr/bin/clang
CFLAGS := -fobjc-arc -O2 -Wall -Wextra -Wno-deprecated-declarations -mmacosx-version-min=12.0 -I src -I .build/generated
APP := 网络分流开关.app
.PHONY: build generate test test-ui verify status diagnostics lint ui-binaries account-binary account-test

ifneq ($(wildcard .local/profile.json),)
# Run the ordinary recipes against a private copy, never edit tracked inputs.
build generate verify lint test ui-binaries account-binary account-test test-ui diagnostics:
	$(PYTHON) scripts/with-profile.py $@
else
build: generate
	$(PYTHON) scripts/build.py

generate:
	$(PYTHON) scripts/config-gen.py

verify: generate
	$(PYTHON) scripts/build.py --verify

lint: generate
	@for f in backend/* .build/generated/config-network .build/generated/mount-network .build/generated/*.zsh tools/*.command; do /bin/zsh -fn "$$f" || exit 1; done
	/usr/bin/plutil -lint src/Info.plist launchd/*.plist resources/*.lproj/*.strings

test: lint account-test
	$(PYTHON) tests/test-localization.py
	$(PYTHON) tests/test-rules.py
	$(PYTHON) tests/test-routing-config.py
	$(PYTHON) tests/test-switch.py
	$(PYTHON) tests/test-shares.py
	$(PYTHON) tests/test-hosts.py

ui-binaries: generate
	@mkdir -p .build/previews
	$(CLANG) $(CFLAGS) -framework AppKit -framework CoreWLAN -framework CoreLocation -framework SystemConfiguration -framework Security -framework NetFS tests/check-config.m -o .build/check-config
	$(CLANG) $(CFLAGS) -framework AppKit -framework CoreWLAN -framework CoreLocation -framework SystemConfiguration -framework Security -framework NetFS tests/check-panel.m -o .build/check-panel

account-binary: generate
	$(CLANG) $(CFLAGS) -framework AppKit -framework CoreWLAN -framework CoreLocation -framework SystemConfiguration -framework Security -framework NetFS tests/check-account.m -o .build/check-account

account-test: account-binary
	$(PYTHON) tests/test-account.py

test-ui: ui-binaries account-binary
	.build/check-config
	.build/check-panel
	.build/check-account

diagnostics:
	@mkdir -p .build
	$(CLANG) -fobjc-arc -O2 -framework Foundation tools/native_check.m -o .build/native_check
endif

status:
	@"./$(APP)/Contents/MacOS/NetworkSwitch" --status

.PHONY: check-public
check-public:
	$(PYTHON) scripts/check-public.py
