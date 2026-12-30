package server

import (
	"strings"

	"fujiacro/internal/game"
	"fujiacro/internal/proto"
)

// Line is one row of a client's chat.
type Line struct {
	Style, Seat, Lead byte
	Text              string
}

var few = strings.NewReplacer("'", "", `"`, "", "`", "", "!", ".", ",", ".", ";", ":", "(", "-", ")", "-",
	"[", "-", "]", "-", "{", "-", "}", "-", "<", "-", ">", "-", "_", "-", "~", "-", "|", "I", "\\", "/", "&", "+",
	"@", " AT ", "#", "NO.", "%", " PCT", "^", "")

// Few folds text to the letters a CapFew client has.
func Few(text string) string { return few.Replace(text) }

// Wrap breaks what was said into rows of cols letters. The rows after the
// first are set in a little, and carry no lead.
func Wrap(it game.Item, cols int, upper bool) []Line {
	lead := it.Lead
	switch it.Style {
	case proto.StChat, proto.StResult:
		lead += ":"
	case proto.StEntry:
		lead += "."
	}
	indent := 2
	if cols <= 24 {
		indent = 1
	}
	var out []Line
	cur, bare := lead, lead == "" // bare: nothing on this row to put a space after
	flush := func() {
		l := Line{Style: byte(it.Style), Seat: byte(it.Seat), Text: cur}
		if len(out) == 0 {
			l.Lead = byte(len(lead))
		}
		out = append(out, l)
		cur, bare = strings.Repeat(" ", indent), true
	}
	for _, w := range strings.Fields(it.Text) {
		sep := " "
		if bare {
			sep = ""
		}
		if len(cur)+len(sep)+len(w) > cols && len(w) <= cols-indent {
			flush()
			sep = ""
		}
		for len(cur)+len(sep)+len(w) > cols { // a word longer than a row is cut
			n := cols - len(cur) - len(sep)
			if n < 1 {
				flush()
				sep = ""
				continue
			}
			cur += sep + w[:n]
			w, sep = w[n:], ""
			flush()
		}
		cur += sep + w
		bare = false
	}
	flush()
	if upper {
		for i := range out {
			out[i].Text = strings.ToUpper(out[i].Text)
		}
	}
	return out
}
