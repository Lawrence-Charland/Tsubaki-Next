#compdef tsubaki
_tsubaki() {
    local out i
    local -a candidates ctx args
    local has_file=0
    for ((i = 2; i < CURRENT; i++)); do
        ctx+=("${words[i]}")
    done
    (( CURRENT > 2 )) && args=(--prev="${words[CURRENT - 1]}")
    if out=$(tsubaki __complete "${args[@]}" -- "${ctx[@]}" 2>/dev/null); then
        if [[ -n $out ]]; then
            if [[ $out == *__FILE__ ]]; then
                has_file=1
                out="${out%__FILE__}"
            fi
            candidates=(${=out})
            (( ${#candidates[@]} )) && compadd -- "${candidates[@]}"
            (( has_file )) && _files
        else
            _files
        fi
    else
        local list
        list=$(tsubaki -C 2>/dev/null)
        candidates=(${=list})
        (( ${#candidates[@]} )) && compadd -- "${candidates[@]}"
        _files
    fi
}
# sourced defines the function; autoloaded runs this file as _tsubaki
if [[ ${funcstack[1]} == _tsubaki ]]; then
    _tsubaki "$@"
else
    compdef _tsubaki tsubaki
fi
