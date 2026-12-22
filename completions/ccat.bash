# bash completion for ccat

_ccat() {
    local cur prev opts cmd
    COMPREPLY=()
    cur=${COMP_WORDS[COMP_CWORD]}
    prev=${COMP_WORDS[COMP_CWORD - 1]}
    cmd=${COMP_WORDS[0]}
    opts="-A -b -e -E -n -s -t -T -u -v -h -V --show-all --number-nonblank --show-ends --number --squeeze-blank --show-tabs --show-nonprinting --color --no-color --theme --ansi256 --lang --language --list-themes --list-langs --help --version"

    case "$cur" in
        --theme=*)
            COMPREPLY=( $(compgen -P "--theme=" -W "$("$cmd" --list-themes 2>/dev/null)" -- "${cur#--theme=}") )
            return 0
            ;;
        --lang=*|--language=*)
            local prefix=${cur%%=*}=
            COMPREPLY=( $(compgen -P "$prefix" -W "$("$cmd" --list-langs 2>/dev/null | awk '{print $1}')" -- "${cur#*=}") )
            return 0
            ;;
        --color=*)
            COMPREPLY=( $(compgen -P "--color=" -W "auto always never" -- "${cur#--color=}") )
            return 0
            ;;
    esac

    case "$prev" in
        --theme)
            COMPREPLY=( $(compgen -W "$("$cmd" --list-themes 2>/dev/null)" -- "$cur") )
            return 0
            ;;
        --lang|--language)
            COMPREPLY=( $(compgen -W "$("$cmd" --list-langs 2>/dev/null | awk '{print $1}')" -- "$cur") )
            return 0
            ;;
        --color)
            COMPREPLY=( $(compgen -W "auto always never" -- "$cur") )
            return 0
            ;;
    esac

    if [[ "$cur" == -* ]]; then
        COMPREPLY=( $(compgen -W "$opts" -- "$cur") )
    else
        COMPREPLY=( $(compgen -f -- "$cur") )
    fi
    return 0
}

complete -F _ccat ccat
