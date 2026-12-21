# tsubaki completion
_tsubaki() {
    local cur="${COMP_WORDS[COMP_CWORD]}"
    local -a ctx=() args=()
    local i out
    for ((i = 1; i < COMP_CWORD; i++)); do
        ctx+=("${COMP_WORDS[i]}")
    done
    (( COMP_CWORD > 1 )) && args=(--prev="${COMP_WORDS[COMP_CWORD - 1]}")
    COMPREPLY=()
    if out=$(tsubaki __complete "${args[@]}" -- "${ctx[@]}" 2>/dev/null); then
        if [[ -n $out ]]; then
            mapfile -t COMPREPLY < <(compgen -W "${out%__FILE__}" -- "$cur")
            [[ $out == *__FILE__ ]] &&
                mapfile -t -O "${#COMPREPLY[@]}" COMPREPLY < <(compgen -f -- "$cur")
        else
            mapfile -t COMPREPLY < <(compgen -f -- "$cur")
        fi
    else
        local words
        words=$(tsubaki -C 2>/dev/null)
        [[ -n $words ]] &&
            mapfile -t COMPREPLY < <(compgen -W "$words" -- "$cur")
    fi
}
complete -o default -o filenames -F _tsubaki tsubaki
