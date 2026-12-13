# SPDX-License-Identifier: GPL-2.0-only
#!/usr/bin/env bash
# Print the plugin's log from the PS3.   ./log.sh [ps3-ip]
curl -s -m 20 "ftp://${1:-192.168.1.4}/dev_hdd0/plugins/gippad.log" || echo "(no log yet)"
