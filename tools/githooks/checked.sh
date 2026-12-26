# For git's hooks beside this file: checked <rule> <check ...> runs a check and shows what it says. When the check
# refuses, counts it under that rule of tools/hook_counts.py and stops the hook, counted or not.
checked() {
    rule=$1
    shift
    said=$("$@")
    code=$?
    [ -z "$said" ] || printf '%s\n' "$said"
    [ $code -eq 0 ] && return 0
    printf '%s\n' "$said" | python -I tools/hook_counts.py "$rule" "$(basename "$0")"
    exit 1
}
