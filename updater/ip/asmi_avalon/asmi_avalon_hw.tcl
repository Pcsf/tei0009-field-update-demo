# Platform Designer component for the ASMI Avalon wrapper.
#
# Declaring it as a component keeps the whole path inside one system: the
# processor's data manager reaches the Avalon slave through the interconnect,
# and only the ASMI conduits leave, to meet the ASMI IP in the same system.
package require -exact qsys 16.0

set_module_property NAME         asmi_avalon
set_module_property DISPLAY_NAME "ASMI Avalon Wrapper"
set_module_property VERSION      1.0
set_module_property GROUP        "Configuration"
set_module_property AUTHOR       "Pcsf"
set_module_property DESCRIPTION  "Avalon-MM front end to ASMI Parallel, with a write window guard"
set_module_property EDITABLE     false
set_module_property ELABORATION_CALLBACK elaborate

add_fileset synth QUARTUS_SYNTH generate_synth
set_fileset_property synth TOP_LEVEL asmi_avalon
add_fileset sim_vhdl SIM_VHDL generate_synth
set_fileset_property sim_vhdl TOP_LEVEL asmi_avalon

proc generate_synth { name } {
    add_fileset_file asmi_avalon.vhd VHDL PATH "../../rtl/asmi_avalon.vhd" TOP_LEVEL_FILE
}

# The write window. Generics rather than registers: software must not be able to
# move the boundary that protects the golden image.
add_parameter WRITE_FLOOR NATURAL 1048576
set_parameter_property WRITE_FLOOR DISPLAY_NAME "Writable window, first byte"
set_parameter_property WRITE_FLOOR HDL_PARAMETER true
set_parameter_property WRITE_FLOOR ALLOWED_RANGES {0:16777215}

add_parameter WRITE_CEIL NATURAL 2097152
set_parameter_property WRITE_CEIL DISPLAY_NAME "Writable window, first byte beyond"
set_parameter_property WRITE_CEIL HDL_PARAMETER true
set_parameter_property WRITE_CEIL ALLOWED_RANGES {0:16777216}

add_interface clk   clock sink
add_interface_port clk clk clk Input 1

add_interface reset reset sink
set_interface_property reset associatedClock clk
add_interface_port reset reset reset Input 1

add_interface avs avalon end
set_interface_property avs associatedClock clk
set_interface_property avs associatedReset reset
set_interface_property avs addressUnits WORDS
add_interface_port avs avs_address   address   Input  3
add_interface_port avs avs_read      read      Input  1
add_interface_port avs avs_write     write     Input  1
add_interface_port avs avs_writedata writedata Input  32
add_interface_port avs avs_readdata  readdata  Output 32

proc elaborate {} {
    # One conduit interface PER SIGNAL, mirroring how ASMI Parallel declares
    # its own. Conduits connect by matching signal role within an interface, so
    # a single combined conduit cannot attach to seventeen separate ones — the
    # connections are accepted and then silently carry nothing.
    foreach {port dir width} {
        asmi_addr          Output 24
        asmi_read          Output 1
        asmi_rden          Output 1
        asmi_write         Output 1
        asmi_datain        Output 8
        asmi_shift_bytes   Output 1
        asmi_sector_erase  Output 1
        asmi_wren          Output 1
        asmi_read_rdid     Output 1
        asmi_read_status   Output 1
        asmi_dataout       Input  8
        asmi_busy          Input  1
        asmi_data_valid    Input  1
        asmi_status_out    Input  8
        asmi_illegal_write Input  1
        asmi_illegal_erase Input  1
        asmi_rdid_out      Input  8
    } {
        # The role is the ASMI-side name, so each interface pairs with exactly
        # one of the IP's conduits.
        set role [string range $port 5 end]
        # No associatedClock/Reset: ASMI Parallel declares none on its
        # conduits, and Platform Designer refuses to pair a conduit that has a
        # clock domain with one that has not.
        add_interface $port conduit end
        add_interface_port $port $port $role $dir $width
    }
}
