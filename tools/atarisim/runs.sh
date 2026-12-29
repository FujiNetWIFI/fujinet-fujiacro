# runs.sh -- sourced: `run NAME SCRIPT [VAR=value ...]` is rig.sh in a rig and
# an OUTDIR of its own (build/rig-NAME, build/shots/NAME, build/NAME.out), so
# several can go at once; no run lasts over two minutes and a half.
SIM=${SIM:-atarisim}     # (or a2rig, cocosim, dossim, adamsim, zxsim, h89sim, intvsim)
run() {
    local n=$1 s=$2; shift 2
    env "$@" RIG=$PWD/build/rig-$n timeout ${LIMIT:-150} tools/$SIM/rig.sh tools/$SIM/scripts/$s.txt build/shots/$n > build/$n.out 2>&1
}
BAD="python3 $PWD/tools/atarisim/badlink.py"
