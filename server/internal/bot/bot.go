// Package bot writes the bots' answers: a sentence's shape for each number
// of letters, filled from a small word list of our own (words.go).
package bot

import (
	"math/rand/v2"
	"strings"
)

// Names are the bots'.
var Names = []string{"BLEEP", "MODEM", "GLITCH", "POKEY", "STATIC", "KLUDGE", "BAUDY", "NYBBLE", "PIXEL", "GIZMO"}

// a: adjective, n: things, v: what they do, d: how, w: one of someone's
// names or a lone person, i: what someone does (with an s), p: a preposition
var shapes = map[int][]string{
	3: {"anv", "nvd", "wia", "win"},
	4: {"anvd", "anvn", "wian", "nvan"},
	5: {"anvan", "wiand", "aanvd", "wianp"},
	6: {"anvand", "anvnpn", "wianpn", "aanvan"},
	7: {"anvanpn", "wianpan", "aanvand", "anvnpan"},
}

// Write answers letters. A letter with no word of the kind wanted takes
// one of another kind.
func Write(rng *rand.Rand, letters string) string {
	sh := shapes[len(letters)]
	if sh == nil {
		return ""
	}
	shape := sh[rng.IntN(len(sh))]
	var out []string
	for i := 0; i < len(letters); i++ {
		out = append(out, pick(rng, shape[i], letters[i]))
	}
	s := strings.Join(out, " ")
	return strings.ToUpper(s[:1]) + s[1:]
}

func pick(rng *rand.Rand, kind, letter byte) string {
	for _, k := range []byte{kind, 'a', 'n', 'v'} {
		var fit []string
		for _, w := range words[k] {
			if w[0]|0x20 == letter|0x20 {
				fit = append(fit, w)
			}
		}
		if len(fit) > 0 {
			return fit[rng.IntN(len(fit))]
		}
	}
	return string(letter)
}
