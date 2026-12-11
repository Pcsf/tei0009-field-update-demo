#!/bin/sh
# The LiteEth generator emits its own constraints naming internal nets as though
# the MAC were the top level, so they cannot be sourced directly; the project
# translates them by hand into constraints/timing.sdc. Nothing links the two, so
# a regenerated MAC would leave the translation silently stale. This compares the
# generated file against the revision that was translated and stops the build if
# they differ.
set -eu

GENERATED="../ip/liteeth/liteeth_mac.sdc"
RECORDED="../ip/liteeth/liteeth_mac.sdc.sha256"
TRANSLATION="constraints/timing.sdc"

[ -f "$GENERATED" ] || { echo "constraint check: $GENERATED is missing" >&2; exit 1; }
[ -f "$RECORDED" ]  || { echo "constraint check: $RECORDED is missing; record it with sha256sum" >&2; exit 1; }

if sha256sum -c --status "$RECORDED" 2>/dev/null; then
    exit 0
fi

cat >&2 <<MSG

constraint check FAILED

  $GENERATED has changed since its constraints were translated into
  $TRANSLATION.

  The generated file is not read by the build. Anything new in it -- a clock, a
  clock-domain crossing, a false path -- exists in the design but is not being
  constrained until it is translated by hand.

  Read the generated file, carry the changes into $TRANSLATION using this
  project's port names, then record the new revision:

      sha256sum $GENERATED > $RECORDED

MSG
exit 1
