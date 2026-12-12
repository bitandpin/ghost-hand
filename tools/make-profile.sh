#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Bit & Pin
#
# Writes a Ghost Hand identity profile from a USB mouse connected to this
# Linux host. Needs only bash and coreutils; no root.
#
#   tools/make-profile.sh                    list the connected mice
#   tools/make-profile.sh VID:PID            print a profile for one of them
#   tools/make-profile.sh VID:PID -o FILE    write it to FILE
#
# When two connected devices share a VID:PID, give the port name from the
# list (for example 1-3.2) instead.
#
# The profile goes to stdout or FILE; a report of how closely the firmware can
# reproduce the device goes to stderr.

set -u
export LC_ALL=C # strings are measured and cut in bytes, as the firmware does

SYSFS=/sys/bus/usb/devices
SOURCE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/main/usb_descriptors.cpp"

# What the firmware always presents, whatever the profile says.
FIRMWARE_ENDPOINT_SIZE=8
FIRMWARE_INTERVAL=10ms
FIRMWARE_ATTRIBUTES=80 # bus powered; the profile can add remote wakeup (a0)
FIRMWARE_MAX_POWER=100mA
FIRMWARE_BCD_HID=0110
FIRMWARE_HID_COUNTRY=00
MAX_STRING_LEN=31
MOUSE_USAGE=05010902 # usage page Generic Desktop, usage Mouse

die() {
    echo "$*" >&2
    exit 1
}

# Prints a numeric sysfs attribute without surrounding blanks.
attr() {
    local value=""
    [ -r "$1" ] && read -r value <"$1"
    printf '%s' "$value"
}

# Prints a string sysfs attribute, keeping leading and trailing blanks. The
# text comes from the device, so control characters are removed: they have no
# place in a profile or on the terminal.
string_attr() {
    local value=""
    [ -r "$1" ] && IFS= read -r value <"$1"
    printf '%s' "${value//[[:cntrl:]]/}"
}

has_control_characters() {
    local value=""
    [ -r "$1" ] && IFS= read -r value <"$1"
    [[ "$value" == *[[:cntrl:]]* ]]
}

# Prints "bcdHID country length" of the HID descriptor of interface $2, read
# from the raw descriptors of device directory $1.
hid_descriptor() {
    local hex pos=0 len type itf=""
    hex="$(hex_of "$1/descriptors")"
    while [ $((pos + 4)) -le "${#hex}" ]; do
        len=$((16#${hex:pos:2}))
        type="${hex:pos+2:2}"
        [ "$len" -ge 2 ] || return 1
        if [ "$type" = 04 ]; then
            itf="${hex:pos+4:2}"
        elif [ "$type" = 21 ] && [ "$itf" = "$2" ] && [ "$len" -ge 9 ]; then
            echo "${hex:pos+6:2}${hex:pos+4:2} ${hex:pos+8:2} $((16#${hex:pos+16:2}${hex:pos+14:2}))"
            return 0
        fi
        pos=$((pos + len * 2))
    done
    return 1
}

hex_of() {
    od -An -v -tx1 "$1" 2>/dev/null | tr -d ' \n'
}

# Prints the HID report descriptor of an interface directory as hex, or nothing.
report_descriptor() {
    local file
    for file in "$1"/*/report_descriptor; do
        [ -r "$file" ] && hex_of "$file"
        return
    done
}

is_mouse_interface() {
    [ "$(attr "$1/bInterfaceClass")" = 03 ] || return 1
    [ "$(attr "$1/bInterfaceProtocol")" = 02 ] && return 0
    [[ "$(report_descriptor "$1")" == "$MOUSE_USAGE"* ]]
}

# Prints the first mouse interface directory of a device directory.
mouse_interface() {
    local itf
    for itf in "$1/${1##*/}":*; do
        if [ -d "$itf" ] && is_mouse_interface "$itf"; then
            printf '%s' "$itf"
            return 0
        fi
    done
    return 1
}

device_name() {
    local name
    name="$(string_attr "$1/manufacturer") $(string_attr "$1/product")"
    name="${name# }"
    name="${name% }"
    printf '%s' "${name:-(no strings)}"
}

list_mice() {
    local dev found=0
    for dev in "$SYSFS"/*; do
        [ -f "$dev/idVendor" ] || continue
        mouse_interface "$dev" >/dev/null || continue
        echo "$(attr "$dev/idVendor"):$(attr "$dev/idProduct")  ${dev##*/}  $(device_name "$dev")"
        found=1
    done
    [ "$found" = 1 ] || die "No HID mouse is connected."
}

# Prints the firmware's report descriptor as hex: "plain" without the vendor
# feature report, "featured" with it.
firmware_descriptor() {
    [ -r "$SOURCE" ] || die "cannot read $SOURCE"
    awk -v want="$1" '
        /VENDOR_FEATURE_LEN[ \t]*=/ { split($0, part, "="); feature_len = part[2] + 0 }
        /s_hid_report_descriptor\[\][ \t]*=/ { inside = 1; next }
        inside && /^};/ { inside = 0 }
        !inside { next }
        /^[ \t]*#if/ { feature = 1; next }
        /^[ \t]*#endif/ { feature = 0; next }
        feature && want == "plain" { next }
        {
            count = split($0, token, ",")
            for (i = 1; i <= count; i++) {
                gsub(/[ \t]/, "", token[i])
                if (token[i] == "VENDOR_FEATURE_LEN") {
                    out = out sprintf("%02x", feature_len)
                } else if (token[i] ~ /^0[xX][0-9a-fA-F][0-9a-fA-F]$/) {
                    out = out tolower(substr(token[i], 3))
                } else if (token[i] != "") {
                    bad = token[i]
                }
            }
        }
        END {
            if (bad != "" || out == "") {
                exit 1
            }
            print out
        }' "$SOURCE" || die "cannot parse the report descriptor in $SOURCE"
}

kconfig_string() {
    local text="${1:0:MAX_STRING_LEN}"
    # Do not leave half of a multi-byte character at the cut.
    if [ "${#1}" -gt "$MAX_STRING_LEN" ]; then
        while [[ "$text" == *[!\ -~] ]]; do
            text="${text%?}"
        done
    fi
    text="${text//\\/\\\\}"
    text="${text//\"/\\\"}"
    printf '"%s"' "$text"
}

EXACT=1
note() {
    echo "- $*" >&2
}
differs() {
    EXACT=0
    note "$@"
}

make_profile() {
    local dev="$1" output="$2"
    local vid pid itf descriptor plain featured vendor_feature=0
    vid="$(attr "$dev/idVendor")"
    pid="$(attr "$dev/idProduct")"
    itf="$(mouse_interface "$dev")" || die "$vid:$pid ($(device_name "$dev")) has no HID mouse interface"

    plain="$(firmware_descriptor plain)" || exit 1
    featured="$(firmware_descriptor featured)" || exit 1
    descriptor="$(report_descriptor "$itf")"
    [ "$descriptor" = "$featured" ] && vendor_feature=1

    local profile
    profile="# Identity profile read from a connected $vid:$pid device.
# Only use an identity you are entitled to use; names and IDs belong to their
# owners. Usage: see \"Identity profiles\" in README.md.
CONFIG_GHOST_USB_VID=0x${vid^^}
CONFIG_GHOST_USB_PID=0x${pid^^}
CONFIG_GHOST_USB_BCD_DEVICE=0x$(attr "$dev/bcdDevice" | tr a-f A-F)
CONFIG_GHOST_USB_MANUFACTURER=$(kconfig_string "$(string_attr "$dev/manufacturer")")
CONFIG_GHOST_USB_PRODUCT=$(kconfig_string "$(string_attr "$dev/product")")
CONFIG_GHOST_USB_SERIAL=$(kconfig_string "$(string_attr "$dev/serial")")"
    [ "$vendor_feature" = 1 ] && profile+=$'\nCONFIG_GHOST_HID_VENDOR_FEATURE=y'
    local ep0 attributes
    ep0="$(attr "$dev/bMaxPacketSize0")"
    attributes="$(attr "$dev/bmAttributes")"
    case "$ep0" in
    8 | 16 | 32) profile+=$'\n'"CONFIG_GHOST_USB_EP0_SIZE_$ep0=y" ;;
    esac
    [ "$attributes" = a0 ] && profile+=$'\nCONFIG_GHOST_USB_REMOTE_WAKEUP=y'

    if [ -n "$output" ]; then
        printf '%s\n' "$profile" >"$output" || die "cannot write $output"
        echo "wrote $output" >&2
    else
        printf '%s\n' "$profile"
    fi

    echo >&2
    echo "$vid:$pid $(device_name "$dev")" >&2

    local interfaces=0 other
    for other in "$dev/${dev##*/}":*; do
        [ -d "$other" ] && interfaces=$((interfaces + 1))
    done
    [ "$interfaces" = 1 ] || differs "the device has $interfaces interfaces; the firmware has one mouse interface"

    if [ -z "$descriptor" ]; then
        differs "the report descriptor could not be read (no HID driver bound to the mouse interface)"
    elif [ "$descriptor" = "$plain" ]; then
        note "report descriptor: identical ($((${#plain} / 2)) bytes)"
    elif [ "$descriptor" = "$featured" ]; then
        note "report descriptor: identical with the vendor feature report ($((${#featured} / 2)) bytes)"
    else
        differs "report descriptor: $((${#descriptor} / 2)) bytes, the firmware has $((${#plain} / 2)) or $((${#featured} / 2)), and the content differs"
        echo "  device:   $descriptor" >&2
        echo "  firmware: $plain" >&2
    fi

    local hid bcd_hid country raw_len
    if hid="$(hid_descriptor "$dev" "$(attr "$itf/bInterfaceNumber")")"; then
        read -r bcd_hid country raw_len <<<"$hid"
        [ "$bcd_hid" = "$FIRMWARE_BCD_HID" ] ||
            differs "bcdHID ${bcd_hid:0:2}.${bcd_hid:2}; the firmware reports ${FIRMWARE_BCD_HID:0:2}.${FIRMWARE_BCD_HID:2}"
        [ "$country" = "$FIRMWARE_HID_COUNTRY" ] ||
            differs "HID country code 0x$country; the firmware reports 0x$FIRMWARE_HID_COUNTRY"
        if [ -n "$descriptor" ] && [ "$raw_len" != $((${#descriptor} / 2)) ]; then
            differs "the device announces a $raw_len-byte report descriptor but the kernel presents $((${#descriptor} / 2)) bytes: a driver rewrote it, so the comparison above is not against what the device sends"
        fi
    else
        differs "the HID descriptor could not be read, so bcdHID and the country code are unchecked"
    fi

    local subclass protocol
    subclass="$(attr "$itf/bInterfaceSubClass")"
    protocol="$(attr "$itf/bInterfaceProtocol")"
    if [ "$subclass" != 01 ] || [ "$protocol" != 02 ]; then
        differs "mouse interface subclass $subclass protocol $protocol; the firmware reports boot subclass 01, protocol 02"
    fi

    local ep endpoints=0 address size interval
    for ep in "$itf"/ep_*; do
        [ -d "$ep" ] || continue
        endpoints=$((endpoints + 1))
        address="$(attr "$ep/bEndpointAddress")"
        size=$((16#$(attr "$ep/wMaxPacketSize")))
        interval="$(attr "$ep/interval")"
        [ "$endpoints" = 1 ] || continue
        [ "$address" = 81 ] || differs "endpoint address 0x$address; the firmware uses 0x81"
        [ "$size" = "$FIRMWARE_ENDPOINT_SIZE" ] ||
            differs "endpoint size $size bytes; the firmware uses $FIRMWARE_ENDPOINT_SIZE"
        [ "$interval" = "$FIRMWARE_INTERVAL" ] ||
            differs "polling interval $interval; the firmware uses $FIRMWARE_INTERVAL at Full-Speed"
    done
    [ "$endpoints" = 1 ] || differs "mouse interface has $endpoints endpoints; the firmware has one interrupt IN"

    local speed version text label value
    speed="$(attr "$dev/speed")"
    case "$speed" in
    12) ;;
    1.5) differs "the device is Low-Speed (1.5 Mbps); the board runs at Full-Speed (High-Speed on ESP32-P4)" ;;
    *) differs "the device runs at $speed Mbps; the board runs at 12 Mbps (480 Mbps with an 8 ms interval on ESP32-P4)" ;;
    esac
    version="$(attr "$dev/version")"
    [ "$version" = 2.00 ] || differs "bcdUSB $version; the firmware reports 2.00"
    case "$ep0" in
    8 | 16 | 32 | 64) ;;
    *) differs "endpoint 0 packet size $ep0; the firmware can use 8, 16, 32 or 64" ;;
    esac
    value="$(attr "$dev/bNumConfigurations")"
    [ "$value" = 1 ] || differs "the device has $value configurations; the firmware has one"
    case "$attributes" in
    "$FIRMWARE_ATTRIBUTES" | a0) ;;
    *) differs "configuration bmAttributes 0x$attributes; the firmware can report 0x$FIRMWARE_ATTRIBUTES or 0xa0" ;;
    esac
    value="$(attr "$dev/bMaxPower")"
    [ "$value" = "$FIRMWARE_MAX_POWER" ] ||
        differs "the device asks for $value; the firmware asks for $FIRMWARE_MAX_POWER"
    for label in manufacturer product serial; do
        text="$(string_attr "$dev/$label")"
        [ "${#text}" -le "$MAX_STRING_LEN" ] ||
            differs "$label string is ${#text} bytes and is cut to $MAX_STRING_LEN"
        [[ "$text" != *[!\ -~]* ]] ||
            differs "$label string has non-ASCII characters, which the firmware cannot send correctly"
        ! has_control_characters "$dev/$label" ||
            differs "$label string has control characters, which were left out of the profile"
    done

    if [ "$EXACT" = 1 ]; then
        echo "An ESP32-S2 or ESP32-S3 build can reproduce this device's descriptors exactly." >&2
        echo "An ESP32-P4 build runs at High-Speed with an 8 ms interval and a 64-byte endpoint 0, so it still differs." >&2
    else
        echo "The profile copies the identity; the differences above remain visible to the host." >&2
    fi
}

usage() {
    sed -n '5,16s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"
}

device=""
output=""
while [ $# -gt 0 ]; do
    case "$1" in
    -h | --help)
        usage
        exit 0
        ;;
    -o | --output)
        [ $# -ge 2 ] || die "$1 needs a file name"
        output="$2"
        shift
        ;;
    -*) die "unknown option $1 (try --help)" ;;
    *)
        [ -z "$device" ] || die "only one device can be given"
        device="$1"
        ;;
    esac
    shift
done

if [ -z "$device" ]; then
    list_mice
    exit 0
fi

matches=()
if [[ "$device" =~ ^[0-9a-fA-F]{4}:[0-9a-fA-F]{4}$ ]]; then
    device="${device,,}"
    for dev in "$SYSFS"/*; do
        [ -f "$dev/idVendor" ] || continue
        [ "$(attr "$dev/idVendor"):$(attr "$dev/idProduct")" = "$device" ] && matches+=("$dev")
    done
    [ "${#matches[@]}" -gt 0 ] || die "no connected device is $device"
    [ "${#matches[@]}" = 1 ] ||
        echo "note: ${#matches[@]} such devices are connected; reading ${matches[0]##*/}. Give the port name to pick another." >&2
elif [[ "$device" =~ ^[0-9]+-[0-9.]+$ ]] && [ -f "$SYSFS/$device/idVendor" ]; then
    matches=("$SYSFS/$device")
else
    die "the device must be VID:PID as lsusb prints it (for example 303a:4004) or a port name from the list"
fi

make_profile "${matches[0]}" "$output"
