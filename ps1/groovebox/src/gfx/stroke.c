/* Stroke font: letters made of lines on a 3x3 point grid, so they scale freely
 * (titles, track names, the WHENZENENDS wordmark). Points:  0 1 2 / 3 4 5 / 6 7 8.
 * Each glyph is a string of point pairs ("0226" = line 0-2 and line 2-6). */
#include <stdint.h>
#include <string.h>

#include "gfx/gfx.h"

static const char *glyph(char c) {
	switch (c) {
	case 'A': return "60022835";   case 'B': return "060115535886"; case 'C': return "200668";
	case 'D': return "0601155776"; case 'E': return "20066834";     case 'F': return "200634";
	case 'G': return "2006688554"; case 'H': return "062835";       case 'I': return "021768";
	case 'J': return "288663";     case 'K': return "063238";       case 'L': return "0668";
	case 'M': return "06044228";   case 'N': return "060828";       case 'O': return "02288660";
	case 'P': return "60022553";   case 'Q': return "0228866048";   case 'R': return "6002255338";
	case 'S': return "2003355886"; case 'T': return "0217";         case 'U': return "066882";
	case 'V': return "0727";       case 'W': return "06644882";     case 'X': return "0826";
	case 'Y': return "042447";     case 'Z': return "022668";
	case '0': return "0228866026"; case '1': return "170168";       case '2': return "0225533668";
	case '3': return "02288635";   case '4': return "033528";       case '5': return "2003355886";
	case '6': return "2006688553"; case '7': return "0226";         case '8': return "0228866035";
	case '9': return "5330022886";
	case '-': return "35";  case '+': return "3517"; case '/': return "62";  case '.': return "77";
	case ':': return "1177"; case '!': return "1477"; case '<': return "2338"; case '>': return "0556";
	default:  return "";
	}
}

/* Draw text with letters w x h pixels; returns the width used. */
int gfx_stroke_text(int x, int y, const char *s, int w, int h, uint32_t rgb) {
	int x0 = x, gap = w / 2 + 2;
	for (; *s; s++) {
		char c = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
		const char *g = glyph(c);
		for (; g[0] && g[1]; g += 2) {
			int a = g[0] - '0', b = g[1] - '0';
			gfx_line(x + (a % 3) * w / 2, y + (a / 3) * h / 2, x + (b % 3) * w / 2, y + (b / 3) * h / 2, rgb);
		}
		x += w + gap;
	}
	return x - x0 - gap;
}

int gfx_stroke_width(const char *s, int w) {
	int n = (int) strlen(s);
	return n ? n * (w + w / 2 + 2) - (w / 2 + 2) : 0;
}
