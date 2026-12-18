#!/bin/bash
# Temporary: lets a double-click run make_projects.py until Weave can create projects from a folder.
cd "$(dirname "$0")" || exit 1
python3 make_projects.py "$@"
status=$?
echo
read -n 1 -s -r -p "Press any key to close."
echo
exit $status
