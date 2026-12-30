#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"

# set output name
out_name=software;

# set default flags
flags=(
    -std=c23
    -Wall
    -Wextra
    -Wpedantic
    -g
);

# set default c compiler
dflt_c_compiler="bllvm";

#-FLAG-PARSE---------------------------------------------------------------------------------------#

# parse flags
c_compiler="$dflt_c_compiler";
sanitize=0;
while getopts ":hc:s" opt; do
    case $opt in
        h)
            echo "usage: $0 [-h] [-s] [-c <compiler>]";
            echo "    -c <compiler>   c compiler to use (default: $dflt_c_compiler)";
            echo "    -s              sanitized build (ASAN + UBSAN, -Og)";
            echo "    -h              show this help"
            exit 0;
            ;;
        c)
            c_compiler="$OPTARG";
            ;;
        s)
            sanitize=1;
            ;;
        \?)
            echo "unknown build flag \`-$OPTARG\` (-h for help)" >&2;
            exit 1;
            ;;
        :)
            echo "build flag \`-$OPTARG\` requires an argument (-h for help)" >&2;
            exit 1;
            ;;
    esac
done
# shift these arguments over
shift $((OPTIND - 1));

#-OPTION-PARSE-------------------------------------------------------------------------------------#

# check c compiler
if ! command -v "$c_compiler" >/dev/null 2>&1 ; then
    echo "c compiler $c_compiler not found" >&2;
    exit 1;
fi

# check sanitization
if (( sanitize )) ; then
    flags+=(
        -Og
        -fsanitize=address,undefined
        -fno-omit-frame-pointer
    );
else
    flags+=(
        -O2
    );
fi

#-COMPILE------------------------------------------------------------------------------------------#

# collect src/ sources
srcs=();
if [[ -d src ]] ; then
    while IFS= read -r -d '' f ; do
        srcs+=("$f");
    done < <(find src -type f -name '*.c' -print0)
fi
if (( ${#srcs[@]} == 0 )) ; then
    echo "missing .c files in src/" >&2;
    exit 1;
fi

# compile
mkdir -p bin;
"$c_compiler" "${flags[@]}" -Iinc "${srcs[@]}" -o "bin/$out_name.out";
