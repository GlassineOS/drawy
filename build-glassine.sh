#!/bin/sh
# SPDX-FileCopyrightText: 2026 GlassineOS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build Drawy on Alpine 3.24 in a container and run its tests, for the host's architecture:
#   build-glassine.sh [OUT]     OUT (default ./out): the build tree, reused by the next run
# The package that devices install is built by GlassineOS/packages (forks/drawy).
set -eu
src=$(cd "$(dirname "$0")" && pwd)
mkdir -p "${1:-$src/out}"
out=$(cd "${1:-$src/out}" && pwd)
exec docker run --rm -v "$src:/src:ro" -v "$out:/out" -e OWNER="$(id -u):$(id -g)" -e JOBS="${JOBS:-}" alpine:3.24 sh -euc '
trap "chown -R $OWNER /out" EXIT
apk add -q build-base cmake samurai extra-cmake-modules font-dejavu kconfig-dev kconfigwidgets-dev \
	kcoreaddons-dev kcrash-dev kdoctools-dev ki18n-dev kiconthemes-dev kuserfeedback-dev \
	kwidgetsaddons-dev kxmlgui-dev qt6-qtbase-dev qt6-qttools-dev syntax-highlighting-dev wayland-dev
cmake -S /src -B /out -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build /out -j "${JOBS:-$(nproc)}"
HOME=/tmp QT_QPA_PLATFORM=offscreen ctest --test-dir /out --output-on-failure
'
