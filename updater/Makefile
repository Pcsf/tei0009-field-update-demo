include ../mk/Makefile

# The generated LiteEth constraints are translated by hand into
# constraints/timing.sdc; this refuses to build if they have changed underneath
# it. Project-specific, so it lives here rather than in the shared framework.
synth: sdc-drift-check

.PHONY: sdc-drift-check
sdc-drift-check:
	@scripts/check_sdc_drift.sh

$(MANUFACTURING_POF): images/two_image.cof images/recovery.sof images/application.sof
	@echo "[QUARTUS] Building page-aware POF..."
	@rm -f "$@" recovery_auto.rpd
	$(QUARTUS_CPF) -c "$<"
	@test -f "$@" -a -f recovery_auto.rpd

$(MANUFACTURING_HEX): $(MANUFACTURING_POF)
	@echo "[QUARTUS] Converting page-aware POF to Intel HEX..."
	@mkdir -p "$(@D)"
	@rm -f "$@"
	$(QUARTUS_CPF) -c "$<" "$@"
	@test -f "$@"
