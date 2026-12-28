#!/bin/bash
# A comment
name="Tystie"
greet() {
    local count=$1
    for file in *.txt; do
        if [[ -f "$file" && $count -gt 0 ]]; then
            echo "${file%.txt}: $(wc -l < "$file")" 'plain'
        fi
    done
}
cat <<'END'
Several lines
END
greet 5
