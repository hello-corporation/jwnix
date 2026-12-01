_jwnix() {
    local cur=${COMP_WORDS[COMP_CWORD]} prev=${COMP_WORDS[COMP_CWORD-1]}
    local firmware='' boot='' prefix='' choices option value i
    COMPREPLY=()
    for ((i = 1; i < COMP_CWORD; i++)); do
        option=${COMP_WORDS[i]}
        value=${COMP_WORDS[i+1]-}
        if [[ $option == *=* ]]; then
            value=${option#*=}
            option=${option%%=*}
        elif [[ $value == = ]]; then
            value=${COMP_WORDS[i+2]-}
        fi
        case $option in
            --) return ;;
            -f|--firmware) firmware=$value ;;
            -b|--boot) boot=$value ;;
        esac
    done

    if [[ $cur == *=* ]]; then
        prev=${cur%%=*}
        prefix=$prev=
        cur=${cur#*=}
    elif [[ $prev == = && $COMP_CWORD -gt 1 ]]; then
        prev=${COMP_WORDS[COMP_CWORD-2]}
    elif [[ $cur == = ]]; then
        cur=''
    fi

    case $prev in
        -f|--firmware)
            case $boot in
                disk) choices=seabios ;;
                embedded) choices=rom ;;
                efi) choices=ovmf ;;
                *) choices='seabios rom ovmf' ;;
            esac
            ;;
        -b|--boot)
            case $firmware in
                seabios) choices=disk ;;
                rom) choices=embedded ;;
                ovmf) choices=efi ;;
                *) choices='disk embedded efi' ;;
            esac
            ;;
        -o|--option-rom)
            case $firmware/$boot in
                rom/*|ovmf/*|*/embedded|*/efi) choices=none ;;
                *) choices='none hello' ;;
            esac
            ;;
        -d|--display) choices='tty gui' ;;
        --workspace)
            case $firmware/$boot in
                ovmf/*|*/efi) choices='efi all' ;;
                rom/*|*/embedded) choices='reset real protected long all' ;;
                seabios/*|*/disk) choices='boot option real protected long all' ;;
                *) choices='boot option reset real protected long efi all' ;;
            esac
            ;;
        --ovmf)
            compopt -o filenames 2>/dev/null || :
            mapfile -t COMPREPLY < <(compgen -f -- "$cur")
            ;;
        -r|--rev)
            while IFS= read -r value; do
                if [[ $value == "$cur"* ]]; then
                    COMPREPLY+=("$value")
                fi
            done < <(printf 'HEAD\n'; git for-each-ref --format='%(refname:short)' refs/heads refs/tags 2>/dev/null)
            ;;
        *)
            choices='-f --firmware -b --boot -o --option-rom -d --display --workspace -r --rev -h --help --'
            case $firmware/$boot in
                ovmf/*|*/efi) choices+=' --ovmf' ;;
                seabios/*|rom/*|*/disk|*/embedded) choices+=' --lord' ;;
                *) choices+=' --ovmf --lord' ;;
            esac
            ;;
    esac
    if [[ -n ${choices-} ]]; then
        mapfile -t COMPREPLY < <(compgen -W "$choices" -- "$cur")
    fi
    if [[ -n $prefix ]]; then
        COMPREPLY=("${COMPREPLY[@]/#/$prefix}")
    fi
}

complete -F _jwnix jwnix
