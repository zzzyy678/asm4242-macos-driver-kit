.PHONY: check verify build test
check: verify build test
verify:
	python3 -B tools/verify.py
build:
	./tools/build.sh
test:
	./tools/test.sh

.PHONY: manifest kext source snapshot
manifest:
	python3 -B tools/verify.py --write
kext: verify
	python3 -B tools/package_kext.py
source:
	./tools/package.sh
snapshot:
	./tools/snapshot.sh
