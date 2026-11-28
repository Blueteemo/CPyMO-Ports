#include "../../cpymo/cpymo_prelude.h"
#ifndef DISABLE_STB_TRUETYPE

#include "../../cpymo/cpymo_error.h"
#include "../../cpymo/cpymo_utils.h"
#include "../../cpymo/cpymo_parser.h"
#include <stdio.h>
#ifdef CPYMO_MAC_LIBRARY_PREVIEW
#include <CoreText/CoreText.h>
#include <limits.h>
#include <glob.h>
#include <sys/stat.h>
#endif

#ifdef __ANDROID__
#include "cpymo_import_sdl2.h"
#endif

#define STB_TRUETYPE_IMPLEMENTATION
#include "../../stb/stb_truetype.h"

#ifdef __UWP__
#include <malloc.h>
#endif

#include "posix_win32.h"

#ifdef __SWITCH__
#include <switch.h>
#endif


stbtt_fontinfo font;
static unsigned char *ttf_buffer = NULL;


static error_t cpymo_backend_font_try_load_font(const char *path)
{
	size_t buf_size = 0;
	
	error_t err = cpymo_utils_loadfile(path, (char **)&ttf_buffer, &buf_size);
	CPYMO_THROW(err);

	const int offset = buf_size >= 12 ? stbtt_GetFontOffsetForIndex(ttf_buffer, 0) : -1;
	if (offset < 0 || stbtt_InitFont(&font, ttf_buffer, offset) == 0) {
		free(ttf_buffer);
		ttf_buffer = NULL;
		return CPYMO_ERR_BAD_FILE_FORMAT;
	}

	printf("[Info] Load font %s.\n", path);

	return CPYMO_ERR_SUCC;
}

#ifdef CPYMO_MAC_LIBRARY_PREVIEW
/* Query Core Text rather than hard-coding a macOS font asset path. Only use the
 * exact Simplified Chinese regular face; the TTC's face order can change. */
static unsigned cpymo_font_be16(const unsigned char *p)
{
    return ((unsigned)p[0] << 8) | p[1];
}

static size_t cpymo_font_be32(const unsigned char *p)
{
    return ((size_t)p[0] << 24) | ((size_t)p[1] << 16) |
           ((size_t)p[2] << 8) | p[3];
}

/* Compare PostScript name ID 6 regardless of language. Some older Apple
 * collections use only a Macintosh Roman record, not Windows UTF-16. */
static bool cpymo_font_name_is(const unsigned char *buf, size_t size, size_t face,
                              const char *wanted)
{
    if (face > size || size-face < 12) return false;
    const size_t count = cpymo_font_be16(buf+face+4);
    if (count > (size-face-12)/16) return false;
    const size_t want = strlen(wanted);
    if (!want || want > 32767) return false;
    for (size_t i=0;i<count;++i) {
        const unsigned char *table = buf+face+12+16*i;
        if (memcmp(table,"name",4)) continue;
        const size_t off=cpymo_font_be32(table+8), length=cpymo_font_be32(table+12);
        if (off > size || length < 6 || length > size-off) return false;
        const unsigned char *names=buf+off;
        const size_t n=cpymo_font_be16(names+2), strings=cpymo_font_be16(names+4);
        if (strings > length || n > (length-6)/12) return false;
        for (size_t j=0;j<n;++j) {
            const unsigned char *rec=names+6+j*12;
            if (cpymo_font_be16(rec+6)!=6) continue;
            const unsigned platform=cpymo_font_be16(rec), enc=cpymo_font_be16(rec+2);
            const bool utf16 = platform==0 || (platform==3 && (enc==0 || enc==1 || enc==10));
            if (!utf16 && !(platform==1 && enc==0)) continue;
            const size_t len=cpymo_font_be16(rec+8), start=cpymo_font_be16(rec+10);
            if (start > length-strings || len > length-strings-start) continue;
            const unsigned char *text=names+strings+start;
            if (!utf16) { if (len==want && !memcmp(text,wanted,want)) return true; continue; }
            if (len!=2*want) continue;
            size_t k=0;
            while (k<want && !text[k*2] && text[k*2+1]==(unsigned char)wanted[k]) ++k;
            if (k==want) return true;
        }
    }
    return false;
}

static error_t cpymo_mac_load_named_font(const char *path, const char *wanted);
static const char *mac_font_system = NULL, *mac_font_local = NULL, *mac_font_local_face = NULL;

void cpymo_mac_set_font_choice(const char *option, const char *value, const char *face)
{
    mac_font_system = !strcmp(option, "--cpymo-system-font") ? value : NULL;
    mac_font_local = !strcmp(option, "--cpymo-local-font") ? value : NULL;
    mac_font_local_face = mac_font_local ? face : NULL;
}

static error_t cpymo_mac_font_choice_system(const char *requested)
{
    if (!requested || !*requested) return CPYMO_ERR_INVALID_ARG;
    CFStringRef key = CFStringCreateWithCString(NULL, requested, kCFStringEncodingUTF8);
    if (!key) return CPYMO_ERR_INVALID_ARG;
    CTFontRef face = CTFontCreateWithName(key, 16, NULL);
    CFStringRef name = face ? CTFontCopyPostScriptName(face) : NULL;
    CFTypeRef url = face ? CTFontCopyAttribute(face, kCTFontURLAttribute) : NULL;
    char path[PATH_MAX];
    const bool exact = name && CFEqual(name,key) && url &&
        CFGetTypeID(url)==CFURLGetTypeID() &&
        CFURLGetFileSystemRepresentation((CFURLRef)url,true,(UInt8 *)path,sizeof(path));
    if (url) CFRelease(url);
    if (name) CFRelease(name);
    if (face) CFRelease(face);
    CFRelease(key);
    return exact ? cpymo_mac_load_named_font(path,requested) : CPYMO_ERR_CAN_NOT_OPEN_FILE;
}

static error_t cpymo_mac_font_choice_local(const char *path, const char *requested)
{
    struct stat st;
    if (!path || stat(path,&st) || !S_ISREG(st.st_mode) || st.st_size<12 || st.st_size>128*1024*1024)
        return CPYMO_ERR_INVALID_ARG;
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL,(const UInt8 *)path,strlen(path),false);
    if (!url) return CPYMO_ERR_INVALID_ARG;
    CFArrayRef descriptors = CTFontManagerCreateFontDescriptorsFromURL(url);
    CFRelease(url);
    if (!descriptors) return CPYMO_ERR_BAD_FILE_FORMAT;
    const CFIndex n = CFArrayGetCount(descriptors);
    bool found = requested == NULL && n == 1;
    if (requested) {
        CFStringRef key = CFStringCreateWithCString(NULL,requested,kCFStringEncodingUTF8);
        if (key) {
            for (CFIndex i=0; i<n; ++i) {
                CFTypeRef name = CTFontDescriptorCopyAttribute(
                    (CTFontDescriptorRef)CFArrayGetValueAtIndex(descriptors,i),kCTFontNameAttribute);
                if (name) { found = CFEqual(name,key); CFRelease(name); }
                if (found) break;
            }
            CFRelease(key);
        }
    }
    CFRelease(descriptors);
    if (!found) return CPYMO_ERR_BAD_FILE_FORMAT;
    return requested ? cpymo_mac_load_named_font(path,requested) : cpymo_backend_font_try_load_font(path);
}

static error_t cpymo_mac_find_pingfang(void)
{
    CTFontRef face = CTFontCreateWithName(CFSTR("PingFangSC-Regular"), 16, NULL);
    if (!face) return CPYMO_ERR_CAN_NOT_OPEN_FILE;
    CFStringRef name = CTFontCopyPostScriptName(face);
    CFTypeRef url = CTFontCopyAttribute(face, kCTFontURLAttribute);
    char path[PATH_MAX];
    const int found = name && CFEqual(name, CFSTR("PingFangSC-Regular")) &&
        url && CFGetTypeID(url) == CFURLGetTypeID() &&
        CFURLGetFileSystemRepresentation((CFURLRef)url, true, (UInt8 *)path, sizeof(path));
    if (url) CFRelease(url);
    if (name) CFRelease(name);
    CFRelease(face);
    if (found && cpymo_mac_load_named_font(path,"PingFangSC-Regular") == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;

    /* Some newer macOS builds return the reserved UI font from Core Text.
       Select the installed retail face by name, without copying system fonts. */
    const char *locations[] = {
        "/System/Library/Fonts/PingFang.ttc",
        "/System/Library/AssetsV2/com_apple_MobileAsset_Font*/*.asset/AssetData/PingFang.ttc"
    };
    for (size_t i = 0; i < sizeof(locations)/sizeof(locations[0]); ++i) {
        glob_t matches = {0};
        if (glob(locations[i], 0, NULL, &matches) == 0) {
            for (size_t j = 0; j < matches.gl_pathc; ++j) {
                if (cpymo_mac_load_named_font(matches.gl_pathv[j],"PingFangSC-Regular") == CPYMO_ERR_SUCC) {
                    globfree(&matches);
                    return CPYMO_ERR_SUCC;
                }
            }
        }
        globfree(&matches);
    }
    return CPYMO_ERR_CAN_NOT_OPEN_FILE;
}

static error_t cpymo_mac_load_named_font(const char *path, const char *wanted)
{
    size_t size = 0;
    unsigned char *buffer = NULL;
    error_t err = cpymo_utils_loadfile(path, (char **)&buffer, &size);
    if (err != CPYMO_ERR_SUCC) return err;
    const int n = size >= 12 ? stbtt_GetNumberOfFonts(buffer) : 0;
    for (int i = 0; i < n; ++i) {
        int offset = stbtt_GetFontOffsetForIndex(buffer, i);
        stbtt_fontinfo test;
        if (offset >= 0 && cpymo_font_name_is(buffer, size, (size_t)offset, wanted) && stbtt_InitFont(&test, buffer, offset)) {
            ttf_buffer = buffer;
            stbtt_InitFont(&font, ttf_buffer, offset);
            printf("[Info] Font PostScript name: %s.\n", wanted);
            return CPYMO_ERR_SUCC;
        }
    }
    free(buffer);
    return CPYMO_ERR_CAN_NOT_OPEN_FILE;
}
#endif

void cpymo_backend_font_free()
{
	if (ttf_buffer) free(ttf_buffer);
	ttf_buffer = NULL;
}

error_t cpymo_backend_font_init(const char *gamedir)
{
	char *path = (char *)alloca((gamedir ? strlen(gamedir) : 0) + 24);
	error_t err = CPYMO_ERR_SUCC;

#ifdef CPYMO_MAC_LIBRARY_PREVIEW
    if (mac_font_system && cpymo_mac_font_choice_system(mac_font_system) == CPYMO_ERR_SUCC)
        return CPYMO_ERR_SUCC;
    if (mac_font_local && cpymo_mac_font_choice_local(mac_font_local, mac_font_local_face) == CPYMO_ERR_SUCC)
        return CPYMO_ERR_SUCC;
    if (mac_font_system || mac_font_local)
        puts("[Warning] Selected font unavailable; using the default font.");
	if (cpymo_mac_find_pingfang() == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;
#endif
	if (gamedir) {
		if (path == NULL) return CPYMO_ERR_OUT_OF_MEM;
		sprintf(path, "%s/system/default.ttf", gamedir);
		err = cpymo_backend_font_try_load_font(path);
		if (err == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;

		sprintf(path, "%s/system/default.otf", gamedir);
		err = cpymo_backend_font_try_load_font(path);
		if (err == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;
	}

#ifdef GAME_SELECTOR_DIR
	err = cpymo_backend_font_try_load_font(GAME_SELECTOR_DIR "/default.ttf");
	if (err == CPYMO_ERR_SUCC) return err;

	err = cpymo_backend_font_try_load_font(GAME_SELECTOR_DIR "/default.otf");
	if (err == CPYMO_ERR_SUCC) return err;
#endif
	
#ifdef GAME_SELECTOR_DIR_2
	err = cpymo_backend_font_try_load_font(GAME_SELECTOR_DIR_2 "/default.ttf");
	if (err == CPYMO_ERR_SUCC) return err;

	err = cpymo_backend_font_try_load_font(GAME_SELECTOR_DIR_2 "/default.otf");
	if (err == CPYMO_ERR_SUCC) return err;
#endif

#ifdef _WIN32
	const char *windir = getenv("windir");
	path = (char *)alloca(strlen(windir) + 32);
	if (path == NULL) return CPYMO_ERR_OUT_OF_MEM;

	const char *fonts[] = {
		"msyh.ttc",
		"msyhbd.ttc",
		"msyhl.ttc",
		"msyi.ttf",
		"meiryo.ttc",
		"meiryob.ttc",
		"mingliub.ttc",
		"msgothic.ttc",
		"msjh.ttc",
		"msjhbd.ttc",
		"msjhl.ttc",
		"msmincho.ttc",
		"simhei.ttf",
		"simkai.ttf",
		"simsun.ttc"
		"simsunb.ttf",
		"simfang.ttf",
		"SIMLI.ttf"
	};

	for (size_t i = 0; i < sizeof(fonts) / sizeof(fonts[0]); ++i) {
		sprintf(path, "%s/fonts/%s", windir, fonts[i]);
		err = cpymo_backend_font_try_load_font(path);
		if (err == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;
	}
#endif

#ifdef __LINUX__
	const char *fonts[] = {
		// Ubuntu
		"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
		"/usr/share/fonts/opentype/noto/NotoSerifCJK-Regular.ttc",
		"/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
		"/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc",

		// Deepin
		"/usr/share/fonts/truetype/unifont/unifont.ttf",
	};

	for (size_t i = 0; i < sizeof(fonts) / sizeof(fonts[0]); ++i) 
		if (cpymo_backend_font_try_load_font(fonts[i]) == CPYMO_ERR_SUCC)
			return CPYMO_ERR_SUCC;
#endif

#ifdef __APPLE__
#ifdef __IOS__
    extern const char *get_ios_directory();
    const char *iosdir = get_ios_directory();
    path = (char *) alloca(strlen(iosdir) + 24);
    if (path == NULL) return CPYMO_ERR_OUT_OF_MEM;

    sprintf(path, "%s/default.ttf", iosdir);
    err = cpymo_backend_font_try_load_font(path);
    if (err == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;

    sprintf(path, "%s/default.otf", iosdir);
    err = cpymo_backend_font_try_load_font(path);
    if (err == CPYMO_ERR_SUCC) return CPYMO_ERR_SUCC;
#else
	const char *fonts[] = {
		"/System/Library/Fonts/STHeiti Medium.ttc",
		"/System/Library/Fonts/STHeiti Light.ttc"
	};

	for (size_t i = 0; i < sizeof(fonts) / sizeof(fonts[0]); ++i)
		if (cpymo_backend_font_try_load_font(fonts[i]) == CPYMO_ERR_SUCC)
			return CPYMO_ERR_SUCC;
#endif
#endif

#ifdef __SWITCH__
	Result r = plInitialize(PlServiceType_User);
	if (R_FAILED(r)) return CPYMO_ERR_NOT_FOUND;

	PlFontData font_infos[PlSharedFontType_Total];
	s32 total_fonts;
	r = plGetSharedFont(SetLanguage_ZHCN, font_infos, PlSharedFontType_Total, &total_fonts);
	if (R_FAILED(r)) return CPYMO_ERR_NOT_FOUND;
	for (s32 i = 1; i < total_fonts; ++i) {		// Skip 0 font, font 0 is shit.
		const void *address = font_infos[i].address;
		if (stbtt_InitFont(&font, address, stbtt_GetFontOffsetForIndex(address, 0)) == 0) {
			continue;
		}

		return CPYMO_ERR_SUCC;
	}
	plExit();
#endif

#ifdef __ANDROID__
	SDL_AndroidShowToast("Can not find /sdcard/pymogames/default.ttf", 1, -1, 0, 0);
#endif

	return CPYMO_ERR_CAN_NOT_OPEN_FILE;
}

#ifndef TEXT_LINE_Y_OFFSET
#define TEXT_LINE_Y_OFFSET 0
#endif


void cpymo_backend_font_render(void *out_or_null, int *w, int *h, cpymo_str text, float scale, float baseline) 
{
	float xpos = 0;

	int width = 0, height = 0;
	float y_base = 0;
	while (text.len > 0) {
		uint32_t codepoint = cpymo_str_utf8_try_head_to_utf32(&text);
		int x0, y0, x1, y1;

		int advance_width, lsb;
		float x_shift = xpos - (float)floor(xpos);
		stbtt_GetCodepointHMetrics(&font, (int)codepoint, &advance_width, &lsb);

		if (codepoint == '\n') {
			xpos = 0;

			y_base += baseline + TEXT_LINE_Y_OFFSET;

			continue;
		}

		stbtt_GetCodepointBitmapBoxSubpixel(&font, (int)codepoint, scale, scale, x_shift, 0, &x0, &y0, &x1, &y1);
		if (out_or_null) {
            const int gw = x1 - x0, gh = y1 - y0;
            const int ox = (int)xpos + x0, oy = (int)(baseline + y0 + y_base);
            if (gw > 0 && gh > 0) {
                unsigned char *dst = (unsigned char *)out_or_null;
                if (ox >= 0 && oy >= 0 && ox <= *w - gw && oy <= *h - gh) {
                    stbtt_MakeCodepointBitmapSubpixel(&font, dst + (size_t)oy * *w + ox,
                        gw, gh, *w, scale, scale, x_shift, 0, (int)codepoint);
                } else if (ox < *w && oy < *h && ox > -gw && oy > -gh &&
                           (size_t)gw <= SIZE_MAX / (size_t)gh) {
                    unsigned char *glyph = malloc((size_t)gw * gh);
                    if (glyph) {
                        stbtt_MakeCodepointBitmapSubpixel(&font, glyph, gw, gh, gw,
                            scale, scale, x_shift, 0, (int)codepoint);
                        const int sx = ox < 0 ? -ox : 0, sy = oy < 0 ? -oy : 0;
                        const int ex = gw < *w - ox ? gw : *w - ox;
                        const int ey = gh < *h - oy ? gh : *h - oy;
                        for (int yy = sy; yy < ey; ++yy) {
                            unsigned char *row = dst + (size_t)(yy + oy) * *w;
                            const unsigned char *src = glyph + (size_t)yy * gw;
                            for (int xx = sx; xx < ex; ++xx)
                                if (src[xx] > row[ox + xx]) row[ox + xx] = src[xx];
                        }
                        free(glyph);
                    }
                }
            }
        }

		xpos += (advance_width * scale);

		cpymo_str text2 = text;
		uint32_t next_char = cpymo_str_utf8_try_head_to_utf32(&text2);
		if (next_char) {
			xpos += scale * stbtt_GetCodepointKernAdvance(&font, codepoint, next_char);
		}

		int new_width = (int)ceil(xpos);
		if (new_width > width) width = new_width;

		int new_height = (int)((y1 - y0) + baseline + y_base);
		if (new_height > height) height = new_height;
	}

	*w = width;
	*h = height;
}

#endif
