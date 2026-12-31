# Used by demo.sh, book.sh and bench.sh: installs the programs they need, if they are missing.
# Usage: need cmake g++ make nc venv

need() {
    local missing=() program gcc sudo=sudo
    for program in "$@"; do
        case $program in
            venv) python3 -c "import venv, ensurepip" 2> /dev/null || missing+=(python3-venv) ;;
            nc)   command -v nc > /dev/null || missing+=(netcat-openbsd) ;;
            *)    command -v "$program" > /dev/null || missing+=("$program") ;;
        esac
    done

    if [ ${#missing[@]} -gt 0 ]; then
        if ! command -v apt-get > /dev/null; then
            echo "Please install these first: ${missing[*]}"
            exit 1
        fi
        echo "Installing ${missing[*]} (this may ask for your password)..."
        [ "$(id -u)" -ne 0 ] || sudo=
        $sudo apt-get update -qq
        $sudo apt-get install -y -qq "${missing[@]}" > /dev/null
    fi

    gcc=$(g++ -dumpversion)
    if [ "${gcc%%.*}" -lt 13 ]; then
        echo "This needs GCC 13 or newer, and yours is $gcc. Ubuntu 24.04 has it."
        exit 1
    fi
}
