#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

#define MG_TLS MG_TLS_OPENSSL
#include "vendor/mongoose.h"

typedef double F64;
typedef float F32;
typedef uint64_t U64;
typedef uint32_t U32;
typedef uint16_t U16;
typedef uint8_t U8;
typedef int64_t I64;
typedef int32_t I32;
typedef int16_t I16;
typedef int8_t I8;
typedef size_t USize;
typedef ssize_t ISize;
typedef struct mg_str Str;
#define countof(A) (sizeof(A) / sizeof(*(A)))
#define ConstStr(A) (Str) { (char *)A, sizeof(A)-1 }

#ifdef TEST
    void test(void);
    static void create_entries(U32 count, U32 tag_count);
#endif

static struct timespec timer;
static void timer_start(void) {
    clock_gettime(CLOCK_MONOTONIC, &timer);
}
static void timer_elapsed(const char *label) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    t.tv_sec -= timer.tv_sec;
    t.tv_nsec -= timer.tv_nsec;
    
    F64 time_ms = (F64)t.tv_sec * 1000.0 + (F64)t.tv_nsec / 1000000.0;
    printf("%s: %.2fms\n", label, time_ms);
}

// #include "clips.c"
#include "clips3.c"

void mg_print_str(const char *preface, struct mg_str str) {
    printf("%s%.*s\n", preface, (int) str.len, str.buf);
}

static const char hex_decode_lut[256] = {
    ['0'] = 0, ['1'] = 1, ['2'] = 2, ['3'] = 3, ['4'] = 4,
    ['5'] = 5, ['6'] = 6, ['7'] = 7, ['8'] = 8, ['9'] = 9,
    ['a'] = 10, ['b'] = 11, ['c'] = 12, ['d'] = 13, ['e'] = 14, ['f'] = 15,
    ['A'] = 10, ['B'] = 11, ['C'] = 12, ['D'] = 13, ['E'] = 14, ['F'] = 15,
};

static const char hex_encode_lut[16] = {
    '0', '1', '2', '3',
    '4', '5', '6', '7',
    '8', '9', 'A', 'B',
    'C', 'D', 'E', 'F',
};

void format_uint_hex(char buf[8], U32 n) {
    buf[0] = hex_encode_lut[(n >> 28) & 0xF];
    buf[1] = hex_encode_lut[(n >> 24) & 0xF];
    buf[2] = hex_encode_lut[(n >> 20) & 0xF];
    buf[3] = hex_encode_lut[(n >> 16) & 0xF];
    buf[4] = hex_encode_lut[(n >> 12) & 0xF];
    buf[5] = hex_encode_lut[(n >>  8) & 0xF];
    buf[6] = hex_encode_lut[(n >>  4) & 0xF];
    buf[7] = hex_encode_lut[(n >>  0) & 0xF];
}

Str uint_str(char buf[8]) {
    Str s = { buf, 8 };
    while (s.len > 1 && s.buf[0] == '0') {
        s.len--;
        s.buf++;
    }
    return s;
}

U32 parse_uint_hex(Str s) {
    U32 n = 0;
    for (U32 l = 0; l < s.len; ++l) {
        char c = s.buf[l];
        n = (n << 4) | (U32)hex_decode_lut[c];
    }
    return n;
}

#define REPLY_SIZE (1024*1024)
static Str reply;
static Str reply_headers;
static const char default_reply_headers[] = "Content-Type: text/html; charset=utf-8\r\n";

#define reply_headers_push_const(s) do {\
    const char _str[] = s;\
    USize _len = sizeof(_str)-1;\
    if (reply_headers.len + _len <= REPLY_SIZE)\
        memcpy(reply_headers.buf + reply_headers.len, _str, _len);\
    reply_headers.len += _len;\
} while (0)

void reply_headers_push_slice(const char *buf, USize len) {
    if (reply_headers.len + len <= REPLY_SIZE)
        memcpy(reply_headers.buf + reply_headers.len, buf, len);
    reply_headers.len += len;
}

void reply_headers_push_uint_hex(U32 n) {
    char idx_buf[8];
    format_uint_hex(idx_buf, n);
    Str idx_str = uint_str(idx_buf);
    reply_headers_push_slice(idx_str.buf, idx_str.len);
}

#define reply_push_const(s) do {\
    const char _str[] = s;\
    USize _len = sizeof(_str)-1;\
    if (reply.len + _len <= REPLY_SIZE)\
        memcpy(reply.buf + reply.len, _str, _len);\
    reply.len += _len;\
} while (0)

void reply_push(const char *str) {
    USize str_len = strlen(str);
    if (reply.len + str_len <= REPLY_SIZE)
        memcpy(reply.buf + reply.len, str, str_len);
    reply.len += str_len;
}

void reply_push_slice(const char *buf, USize len) {
    if (reply.len + len <= REPLY_SIZE)
        memcpy(reply.buf + reply.len, buf, len);
    reply.len += len;
}

void reply_push_uint(U32 n) {
    char digits[10];
    USize len = 0;
    do {
        digits[len++] = '0' + (char)(n % 10);
        n /= 10;
    } while (n);
    
    if (reply.len + len <= REPLY_SIZE) {
        for (; len != 0; --len)
            reply.buf[reply.len++] = digits[len-1];
    }
    reply.len += len;
}

void reply_push_uint_hex(U32 n) {
    char idx_buf[8];
    format_uint_hex(idx_buf, n);
    Str idx_str = uint_str(idx_buf);
    reply_push_slice(idx_str.buf, idx_str.len);
}

char html_char_escape_lut[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 
    32, 33, 38, 113, 117, 111, 116, 59, 35, 36, 37, 38, 97, 109, 112, 59, 
    38, 35, 120, 50, 55, 59, 40, 41, 42, 43, 44, 45, 46, 38, 35, 120, 
    50, 70, 59, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 38, 
    108, 116, 59, 38, 35, 120, 51, 68, 59, 38, 103, 116, 59, 63, 64, 65, 
    66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 
    82, 83, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 38, 103, 
    114, 97, 118, 101, 59, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 
    108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 
    124, 125, 126, 127, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 
    140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 
    156, 157, 158, 159, 160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 
    172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 
    188, 189, 190, 191, 192, 193, 194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 
    204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 
    220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 
    236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 
    252, 253, 254, 255,
    
    // pad a little bit for memcpy overread
    0, 0, 0, 0, 0, 0, 0, 0,
};

// high 6 bits: string size
// low 10 bits: offset into html_char_escape_lut to find string
U16 html_char_size_lut[256] = {
    1024, 1025, 1026, 1027, 1028, 1029, 1030, 1031, 1032, 1033, 1034, 1035, 1036, 1037, 1038, 1039, 
    1040, 1041, 1042, 1043, 1044, 1045, 1046, 1047, 1048, 1049, 1050, 1051, 1052, 1053, 1054, 1055, 
    1056, 1057, 6178, 1064, 1065, 1066, 5163, 6192, 1078, 1079, 1080, 1081, 1082, 1083, 1084, 6205, 
    1091, 1092, 1093, 1094, 1095, 1096, 1097, 1098, 1099, 1100, 1101, 1102, 4175, 6227, 4185, 1117, 
    1118, 1119, 1120, 1121, 1122, 1123, 1124, 1125, 1126, 1127, 1128, 1129, 1130, 1131, 1132, 1133, 
    1134, 1135, 1136, 1137, 1138, 1139, 1140, 1141, 1142, 1143, 1144, 1145, 1146, 1147, 1148, 1149, 
    7294, 1157, 1158, 1159, 1160, 1161, 1162, 1163, 1164, 1165, 1166, 1167, 1168, 1169, 1170, 1171, 
    1172, 1173, 1174, 1175, 1176, 1177, 1178, 1179, 1180, 1181, 1182, 1183, 1184, 1185, 1186, 1187, 
    1188, 1189, 1190, 1191, 1192, 1193, 1194, 1195, 1196, 1197, 1198, 1199, 1200, 1201, 1202, 1203, 
    1204, 1205, 1206, 1207, 1208, 1209, 1210, 1211, 1212, 1213, 1214, 1215, 1216, 1217, 1218, 1219, 
    1220, 1221, 1222, 1223, 1224, 1225, 1226, 1227, 1228, 1229, 1230, 1231, 1232, 1233, 1234, 1235, 
    1236, 1237, 1238, 1239, 1240, 1241, 1242, 1243, 1244, 1245, 1246, 1247, 1248, 1249, 1250, 1251, 
    1252, 1253, 1254, 1255, 1256, 1257, 1258, 1259, 1260, 1261, 1262, 1263, 1264, 1265, 1266, 1267, 
    1268, 1269, 1270, 1271, 1272, 1273, 1274, 1275, 1276, 1277, 1278, 1279, 1280, 1281, 1282, 1283, 
    1284, 1285, 1286, 1287, 1288, 1289, 1290, 1291, 1292, 1293, 1294, 1295, 1296, 1297, 1298, 1299, 
    1300, 1301, 1302, 1303, 1304, 1305, 1306, 1307, 1308, 1309, 1310, 1311, 1312, 1313, 1314, 1315,
};

void reply_html(Str html) {
    USize escaped_size = 0;
    for (USize i = 0; i < html.len; ++i)
        escaped_size += html_char_size_lut[html.buf[i]] >> 10;
    
    // +8 so that memcpy overwrite is still in-bounds
    if (reply.len + escaped_size + 8 > REPLY_SIZE) {
        reply.len += escaped_size;
    } else {
        for (USize i = 0; i < html.len; ++i) {
            char c = html.buf[i];
            U16 size_and_offset = html_char_size_lut[c];
            USize size = size_and_offset >> 10;
            USize offset = size_and_offset & 1023;
            char *new_chars = &html_char_escape_lut[offset];

            // always copying 8 bytes is wayyyyy faster.
            // we set the reply len properly anyways, so it's fine.
            memcpy(&reply.buf[reply.len], new_chars, 8);
            reply.len += size;
        }
    }
}


enum embed_mode {
    EMBED_NONE = 0,
    EMBED_YOUTUBE,
    EMBED_TWITCH_CLIP,
    EMBED_TWITCH_VIDEO,
    EMBED_TWITTER_POST,
};

/* 
    metadata format:
    First byte is special:
        low bits  0..4: version (0)
        high bits 4..8: embed mode
    Then follows these null terminated strings:
        title
        link
        tags (newline separated)
        embed id (only present if embed mode is nonzero)
        timestamp (only present if embed mode is nonzero)
*/
                
char metabuf[META_MAX];

void reply_clip(MetaIdx meta_idx, U32 report_flags, bool show_embed) {
    char *buf = metabuf;

    if (!read_metadata(buf, meta_idx)) {
        // error, just skip
        return;
    }

    reply_push_const("<div class=clip>");
    
    char version = (*buf) >> 4;
    if (version != 0) {
        reply_push_const("Cannot parse metadata: Version too new.");
        return;
    }
    char embed_mode = (*buf) & 0xf;
    
    char *title = buf + 1;
    USize title_len = strlen(title);
    
    char *link = title + title_len + 1;
    USize link_len = strlen(link);

    reply_push_const("<a class=clip-title href=\"");
    reply_push_slice(link, link_len);
    reply_push_const("\">");
    reply_html((Str) { title, title_len });
    reply_push_const("</a>");
    
    reply_push_const("<div class=\"clip-menu-button");
    if (report_flags) {
        reply_push_const(" clip-menu-button-reported");
        reply_push_const("\">🚧");
    } else {
        reply_push_const(
            "\"><svg width=24 height=24 xmlns='http://www.w3.org/2000/svg'>"
                "<circle cx=12 cy=7 r=1.5 />"
                "<circle cx=12 cy=12 r=1.5 />"
                "<circle cx=12 cy=17 r=1.5 />"
            "</svg>"
        );
    }

    reply_push_const("<div class=clip-menu>");

    char meta_idx_buf[8];
    format_uint_hex(meta_idx_buf, meta_idx);
    
    if (report_flags & (1u << REPORT_SPAM)) {
        reply_push_const("<div class=clip-menu-item onclick=\"unreport(this, 'spam', '");
        reply_push_slice(meta_idx_buf, 8);
        reply_push_const("')\">Un-Report (Spam)</div>");
    } else {
        reply_push_const("<div class=clip-menu-item onclick=\"report(this, 'spam', '");
        reply_push_slice(meta_idx_buf, 8);
        reply_push_const("')\">Report (Spam)</div>");
    }
    
    if (report_flags & (1u << REPORT_DUPLICATE)) {
        reply_push_const("<div class=clip-menu-item onclick=\"unreport(this, 'duplicate', '");
        reply_push_slice(meta_idx_buf, 8);
        reply_push_const("')\">Un-Report (Duplicate)</div>");
    } else {
        reply_push_const("<div class=clip-menu-item onclick=\"report(this, 'duplicate', '");
        reply_push_slice(meta_idx_buf, 8);
        reply_push_const("')\">Report (Duplicate)</div>");
    }
    
    if (report_flags & (1u << REPORT_ERROR)) {
        reply_push_const("<div class=clip-menu-item onclick=\"unreport(this, 'error', '");
        reply_push_slice(meta_idx_buf, 8);
        reply_push_const("')\">Un-Report (Typo/Error)</div>");
    } else {
        reply_push_const("<div class=clip-menu-item onclick=\"report(this, 'error', '");
        reply_push_slice(meta_idx_buf, 8);
        reply_push_const("')\">Report (Typo/Error)</div>");
    }
    
    reply_push_const("</div></div>");
    
    char *tags = link + link_len + 1;
    USize tags_len = strlen(tags);
    
    if (!show_embed) embed_mode = EMBED_NONE;
    
    const char *embed = NULL;
    USize embed_len = 0;
    const char *timestamp = NULL;
    USize timestamp_len = 0;
    if (embed_mode != EMBED_NONE) {
        embed = tags + tags_len + 1;
        embed_len = strlen(embed);
        timestamp = embed + embed_len + 1;
        timestamp_len = strlen(timestamp);
    }
    
    if (embed_mode == EMBED_YOUTUBE) {
        reply_push_const("<iframe class=clip-embed preload=metadata width=400 height=225 allowfullscreen src=\"https://www.youtube.com/embed/");
        reply_push_slice(embed, embed_len);
        
        if (timestamp_len) {
            reply_push_const("?start=");
            reply_push_slice(timestamp, timestamp_len);
        }
        
        reply_push_const("\"></iframe>");
    }
    else if (embed_mode == EMBED_TWITCH_CLIP) {
        reply_push_const("<iframe class=clip-embed preload=metadata width=400 height=225 allowfullscreen src=\"https://clips.twitch.tv/embed?clip=");
        reply_push_slice(embed, embed_len);

        if (timestamp_len) {
            reply_push_const("&t=");
            reply_push_slice(timestamp, timestamp_len);
        }
        
        reply_push_const("&autoplay=false&parent=melee.cool\"></iframe>");
    }
    else if (embed_mode == EMBED_TWITCH_VIDEO) {
        reply_push_const("<iframe class=clip-embed preload=metadata width=400 height=225 allowfullscreen src=\"https://player.twitch.tv/?video=v");
        reply_push_slice(embed, embed_len);

        if (timestamp_len) {
            reply_push_const("&t=");
            reply_push_slice(timestamp, timestamp_len);
        }

        reply_push_const("&autoplay=false&parent=melee.cool\"></iframe>");
    }
    else if (embed_mode == EMBED_TWITTER_POST) {
        reply_push_const("<div class=clip-embed>");
        reply_push_const("<script>embed_twitter_post(document.currentScript.parentElement, '");
        reply_push_slice(embed, embed_len);
        reply_push_const("');</script></div>");
    }

    reply_push_const("<div class=tags>");
    Str tag = { tags, 0 };
    while (true) {
        char c = *(tags++);
        if (c == '\n') {
            reply_push_const("<div class=tag>");
                reply_push_slice(tag.buf, tag.len);
                tag.len = 0;
                tag.buf = tags;
            reply_push_const("</div>");
        }
        else if (c == 0)
            break;
        else
            tag.len++;
    }
    reply_push_const("</div>");

    reply_push_const("</div>");
}

#define CLIP_MAX 10

void reply_clips(EntrySearch *search, bool reverse_search, bool embeds) {
    MetaIdx entries[CLIP_MAX];
    USize entry_count = 0;
    
    if (reverse_search) {
        for (; entry_count != CLIP_MAX; ++entry_count) {
            MetaIdx meta_idx = search_prev(search);
            if (meta_idx == META_NULL)
                break;
            entries[entry_count] = meta_idx;
        }
        // reverse entry order
        for (USize i = 0; i < entry_count/2; ++i) {
            MetaIdx a = entries[i];
            MetaIdx b = entries[entry_count - i - 1];
            entries[i] = b;
            entries[entry_count - i - 1] = a;
        }
    } else {
        for (; entry_count != CLIP_MAX; ++entry_count) {
            MetaIdx meta_idx = search_next(search);
            if (meta_idx == META_NULL)
                break;
            entries[entry_count] = meta_idx;
        }
    }
    
    reply_push_const("<div id=clips hx-swap-oob=true>");
    
    if (entry_count == 0)
        reply_push_const("No results");
    
    U32 reasons[CLIP_MAX];
    check_reported(reasons, entries, entry_count);
    
    for (U32 entry_i = 0; entry_i != entry_count; ++entry_i) {
        MetaIdx entry = entries[entry_i];
        reply_clip(entry, reasons[entry_i], embeds);
    }
    reply_push_const("</div>");
}

void reply_clear_error(void) {
    reply_push_const("<div id=err hx-swap-oob=true></div>");
}

void reply_error(const char *err) {
    reply_push_const("<div id=err hx-swap-oob=true>");
    reply_push(err);
    reply_push_const("</div>");
}

void reply_send(struct mg_connection *c) {
    if (reply.len <= REPLY_SIZE && reply_headers.len < REPLY_SIZE) {
        // Headers are cstrings for some reason????
        reply_headers.buf[reply_headers.len] = 0;

        mg_http_reply(c, 200, reply_headers.buf, "%.*s", (int)reply.len, reply.buf);
    } else {
        mg_http_reply(c, 400, default_reply_headers, "Response is too large for internal buffer.");
    }

    reply.len = 0;
    reply_headers.len = sizeof(default_reply_headers)-1;
}

bool invalid_tag(Str tag) {
    // a..z A..Z 0..9 _
    static const U64 tag_char_ok[4] = { 0x3ff000000000000ULL, 0x7fffffe87fffffeULL, 0, 0, };
    
    if (tag.len == 0)
        return true;
    
    U64 ok = 1;
    for (USize i = 0; i < tag.len; ++i) {
        char c = tag.buf[i];
        ok &= tag_char_ok[c >> 6] >> (c & 63);
    }
    
    return (ok & 1) == 0;
}

// https://stackoverflow.com/questions/205923/best-way-to-handle-security-and-avoid-xss-with-user-entered-urls
bool possible_xss_in_link(Str link) {
    // a..z A..Z 0..9 -_+&@#/%?=|~!:,.;()
    static const U64 link_char_ok[4] = { 0xaffffb6a00000000ULL, 0x57fffffe87ffffffULL, 0, 0 };
    
    if (link.len == 0)
        return false;
    
    // ensure http link
    if (link.len < 8)
        return true;

    if (
        memcmp(link.buf, "https://", 8) != 0
        && memcmp(link.buf, "http://", 7) != 0
    ) return true;
    
    // ensure charset ok
    U64 ok = 1;
    for (USize i = 0; i < link.len; ++i) {
        char c = link.buf[i];
        ok &= link_char_ok[c >> 6] >> (c & 63);
    }
    
    return (ok & 1) == 0;
}

void decode_uri(Str *uri_ptr) {
    char *buf = uri_ptr->buf;
    USize len = uri_ptr->len;
    
    USize i_new = 0;
    USize i_old = 0;
    
    while (i_old != len) {
        char c_old = buf[i_old];
        char c_new = c_old;
        if (c_old != '%') {
            i_old++;
        }
        // check for malformed uri
        else if (i_old + 2 >= len) {
            i_old++;
        }
        else {
            char d1 = buf[i_old+1];
            char d2 = buf[i_old+2];
            c_new = (hex_decode_lut[d1] << 4) | hex_decode_lut[d2];
            i_old += 3;
        }
        
        buf[i_new] = (char)c_new;
        i_new++;
    }
    
    *uri_ptr = (Str) { buf, i_new };
}

USize split_idx(Str idx, U32 idxbuf[TAG_MAX]) {
    USize idx_i = 0;
    USize idx_count = 0;
    while (idx_count != TAG_MAX) {
        while (idx_i != idx.len && idx.buf[idx_i] == '-')
            idx_i++;
        USize idx_start = idx_i;
        
        // find idx end
        while (idx_i != idx.len && idx.buf[idx_i] != '-')
            idx_i++;
        USize idx_end = idx_i;
        
        if (idx_end == idx_start)
            break;
        
        Str idx_str = { idx.buf + idx_start, idx_end - idx_start };
        idxbuf[idx_count++] = parse_uint_hex(idx_str);
    }

    return idx_count;
}

static void make_lowercase(Str s) {
    for (USize i = 0; i < s.len; ++i) {
        char c = s.buf[i];
        if ('A' <= c && c <= 'Z')
            s.buf[i] = c - 'A' + 'a';
    }
}

// Returns number of tags.
// Will only fill TAG_MAX tags, even if returned number is greater.
USize split_tags(Str tags, Str tagbuf[TAG_MAX]) {
    USize tag_i = 0;
    USize tag_count = 0;
    while (true) {
        // skip whitespace
        while (tag_i != tags.len && tags.buf[tag_i] == ' ')
            tag_i++;
        USize tag_start = tag_i;
        
        // find tag end
        while (tag_i != tags.len && tags.buf[tag_i] != ' ')
            tag_i++;
        USize tag_end = tag_i;
        
        if (tag_end == tag_start)
            break;
        
        Str tag = { tags.buf + tag_start, tag_end - tag_start };
        if (tag_count < TAG_MAX)
            tagbuf[tag_count] = tag;
        tag_count++;
    }

    return tag_count;
}

/*
twitch embed:
<iframe class="embedIframe__623de" allow="autoplay; fullscreen" frameborder="0" scrolling="no" sandbox="allow-forms allow-modals allow-popups 
    allow-popups-to-escape-sandbox allow-same-origin allow-scripts allow-fullscreen" allowfullscreen="" provider="Twitch" 
    src="https://clips.twitch.tv/embed?clip=ChillyAcceptableFerretStrawBeary-oumAK09a7lKfvCFh&amp;parent=meta.tag" 
    style="position: absolute; top: 0px; left: 0px; max-width: 400px; max-height: 225px;" width="400" height="225"
></iframe>

youtube embed
<iframe class="embedIframe__623de" allow="autoplay; fullscreen" frameborder="0" scrolling="no" sandbox="allow-forms allow-modals allow-popups
    allow-popups-to-escape-sandbox allow-same-origin allow-scripts allow-fullscreen" allowfullscreen="" provider="YouTube"  
    src="https://www.youtube.com/embed/-9Dt2PRBu24?autoplay=1&amp;auto_play=1"
    style="position: absolute; top: 0px; left: 0px; max-width: 400px; max-height: 225px;" width="400" height="225"
></iframe>*/

bool str_contains(Str src, Str find, USize *loc) {
    for (USize i = 0; i + find.len <= src.len; ++i) {
        if (memcmp(src.buf + i, find.buf, find.len) == 0) {
            *loc = i;
            return true; 
        }
    }

    return false;
}

// valid youtube/twitch video id characters:
// a..z | A..Z | 0..9 | - | _
static const U64 id_char_ok[4] = { 0x3ff200000000000ULL, 0x7fffffe87fffffeULL, 0, 0 };

typedef struct EmbedInfo {
    U8 mode;
    Str id;
    Str timestamp;
} EmbedInfo;

// converts links to embeds if recognized.
void convert_link_to_embed(Str link, EmbedInfo *embed) {
    static const Str youtu_be = ConstStr("youtu.be/");
    static const Str youtube_com = ConstStr("youtube.com/watch?v=");
    static const Str twitch_tv = ConstStr("twitch.tv/");
    static const Str twitch_video = ConstStr("/videos/");
    static const Str twitch_clip = ConstStr("/clip/");
    static const Str x_com = ConstStr("x.com/");
    static const Str twitter_com = ConstStr("twitter.com/");
    static const Str twitter_post = ConstStr("/status/");
    static const Str timestamp_attr_qm = ConstStr("?t=");
    static const Str timestamp_attr_and = ConstStr("&t=");
    
    USize loc;
    
    // determine embed mode
    U8 mode = EMBED_NONE;
    Str id = (Str) { 0 };
    Str timestamp = (Str) { 0 };
    
    if (str_contains(link, youtu_be, &loc)) {
        mode = EMBED_YOUTUBE;
        id = (Str) { link.buf + loc + youtu_be.len, 0 };
    } 
    else if (str_contains(link, youtube_com, &loc)) {
        mode = EMBED_YOUTUBE;
        id = (Str) { link.buf + loc + youtube_com.len, 0 };
    }
    else if (str_contains(link, twitch_tv, &loc)) {
        if (str_contains(link, twitch_clip, &loc)) {
            mode = EMBED_TWITCH_CLIP;
            id = (Str) { link.buf + loc + twitch_clip.len, 0 };
        }
        else if (str_contains(link, twitch_video, &loc)) {
            mode = EMBED_TWITCH_VIDEO;
            id = (Str) { link.buf + loc + twitch_video.len, 0 };
        }
    }
    else if (str_contains(link, x_com, &loc) || str_contains(link, twitter_com, &loc)) {
        if (str_contains(link, twitter_post, &loc)) {
            mode = EMBED_TWITTER_POST;
            id = (Str) { link.buf + loc + twitter_post.len, 0 };
        }
    }
    
    if (mode != EMBED_NONE) {
        // extract id from link
        while (link.buf + link.len > id.buf + id.len) {
            char next_char = id.buf[id.len];
            U64 mask = id_char_ok[next_char >> 6];
            U64 bit = 1ULL << (next_char & 63);
            if (mask & bit) { id.len++; } else { break; }
        }

        if (str_contains(link, timestamp_attr_and, &loc))
            timestamp.buf = link.buf + loc + timestamp_attr_and.len;
        else if (str_contains(link, timestamp_attr_qm, &loc))
            timestamp.buf = link.buf + loc + timestamp_attr_qm.len;
    }
    
    // extract timestamp from link
    if (timestamp.buf) {
        if (mode == EMBED_YOUTUBE) {
            // t=1234s
            // Embed formats don't have the trailing s, so we only parse digits.
            while (link.buf + link.len > timestamp.buf + timestamp.len) {
                char next_char = timestamp.buf[timestamp.len];
    
                // only allow digits
                if (((unsigned char)next_char - (unsigned char)'0') <= 9)
                    timestamp.len++;
                else
                    break;
            }
        }
        else if (mode == EMBED_TWITCH_CLIP || mode == EMBED_TWITCH_VIDEO) {
            // t=1h23m45s
            while (link.buf + link.len > timestamp.buf + timestamp.len) {
                char next_char = timestamp.buf[timestamp.len];
    
                // reusing id characters should be fine
                U64 mask = id_char_ok[next_char >> 6];
                U64 bit = 1ULL << (next_char & 63);
                if (mask & bit) { timestamp.len++; } else { break; }
            }
        }
    }
    
    *embed = (EmbedInfo) { mode, id, timestamp };
}

bool str_eq(Str a, Str b) {
    return a.len == b.len && memcmp(a.buf, b.buf, a.len) == 0;
}

// return nonnull on error
const char *construct_metadata(
    Str title,
    Str link,
    Str tags[TAG_MAX],
    USize tag_count
) {
    EmbedInfo embed;
    convert_link_to_embed(link, &embed);

    char *metadata = metabuf;
    USize meta_len = 0;
    
    // copy info byte
    metadata[meta_len++] = (0 << 4) | embed.mode;
    
    // copy title
    if (meta_len + title.len < META_MAX) {
        memcpy(metadata + meta_len, title.buf, title.len);
        metadata[meta_len + title.len] = 0;
    }
    meta_len += title.len + 1;
    
    // copy link
    if (meta_len + link.len < META_MAX) {
        memcpy(metadata + meta_len, link.buf, link.len);
        metadata[meta_len + link.len] = 0;
    }
    meta_len += link.len + 1;
    
    // copy tags
    for (USize i = 0; i < tag_count; ++i) {
        Str tag = tags[i];
        memcpy(metadata + meta_len, tag.buf, tag.len);
        metadata[meta_len + tag.len] = '\n';
        meta_len += tag.len + 1;
    }
    metadata[meta_len++] = 0;
    
    if (embed.mode != EMBED_NONE) {
        // copy embed id
        if (meta_len + embed.id.len < META_MAX) {
            memcpy(metadata + meta_len, embed.id.buf, embed.id.len);
            metadata[meta_len + embed.id.len] = 0;
        }
        meta_len += embed.id.len + 1;
        
        // copy embed timestamp
        if (meta_len + embed.timestamp.len < META_MAX) {
            memcpy(metadata + meta_len, embed.timestamp.buf, embed.timestamp.len);
            metadata[meta_len + embed.timestamp.len] = 0;
        }
        meta_len += embed.timestamp.len + 1;
    }
    
    if (meta_len > META_MAX) {
        return "Title and link are too large!";
    }

    if (tag_count == 0) {
        return "Post is untagged.";
    }
    
    MetaIdx entry = create_entry((Str) { metadata, meta_len });
    if (entry == META_NULL) {
        return "Error creating entry! Please contact server owner.";
    }
    
    mg_print_str("- Added title: ", title);
    mg_print_str("- Added link: ", link);

    for (USize i = 0; i < tag_count; ++i) {
        Str tag = tags[i];
        
        bool already_tagged = false;
        for (USize j = 0; j < i; ++j) {
            // avoid repeated tags
            if (str_eq(tag, tags[j])) {
                already_tagged = true;
                break;
            }
        }

        if (!already_tagged) {
            mg_print_str("- Tagged: ", tag);
            tag_entry(entry, tag);
        }
    }
    
    return NULL;
}

enum UDPEvent {
    UDP_NULL,
    UDP_ERROR,   // client <-> server
    UDP_QUEUE,   // client -> server
    UDP_UNQUEUE,   // client -> server
    UDP_CONNECT, // client <- server
    UDP_MATCHINIT, // client <-> client
};

typedef struct FtFrame {
    U32 frame_idx;
    U32 buttons;
    F32 lstick[2];
} FtFrame;

#define UDP_CUR_VERSION 1

typedef struct PeerAddress {
    U32 public_ip;
    U32 public_port;
    U32 local_ip;
    U32 local_port;
} PeerAddress;

typedef struct UDPPacket {
    U8 event;
    U8 version;
    U8 reserved[6];
    union {
        FtFrame frame[3];
        struct {
            U32 local_ip;
            U32 local_port;
        } queue;
        struct {
            PeerAddress peer;
        } connect;
    };
} UDPPacket;

typedef struct QueueEntry {
    PeerAddress address;
    PeerAddress target_address;
    time_t latest_queue_time;
} QueueEntry;

void ev_handler_udp(struct mg_connection *c, int ev, void *ev_data) {
    static QueueEntry queue[16];

    if (ev == MG_EV_READ) {
        size_t len = c->recv.len;
        c->recv.len = 0;

        UDPPacket resp = {
            .version = UDP_CUR_VERSION,
        };

        if (len < 4) return;
        UDPPacket *udp = (UDPPacket *)c->recv.buf;
        
        if (udp->version != UDP_CUR_VERSION || len != sizeof(UDPPacket)) {
            printf("MALFORMED\n");
            // TODO: err message
            // err: malformed packet
            resp.event = UDP_ERROR;
            mg_send(c, &resp, sizeof(resp));
            return;
        }

        if (udp->event == UDP_UNQUEUE) {
            for (U32 i = 0; i < countof(queue); ++i) {
                if (memcmp(&queue[i].address.public_ip, c->rem.ip, 4) == 0 && queue[i].address.public_port == (U32)c->rem.port) {
                    memset(&queue[i], 0, sizeof(queue[i]));
                    return;
                }
            }
        }

        if (udp->event == UDP_QUEUE) {
            time_t queue_time = time(NULL);

            // find free entry
            // remove from queue if not requeued in 3s
            QueueEntry *free = NULL;
            for (U32 i = 0; i < countof(queue); ++i) {
                if (queue[i].address.public_ip != 0) {
                    if (queue_time - queue[i].latest_queue_time > 3) {
                        memset(&queue[i], 0, sizeof(queue[i]));
                        free = &queue[i];
                    }
                }
                else {
                    free = &queue[i];
                }
            }

            // find if exists in queue already
            QueueEntry *entry = NULL;
            for (U32 i = 0; i < countof(queue); ++i) {
                if (memcmp(&queue[i].address.public_ip, c->rem.ip, 4) == 0 && queue[i].address.public_port == (U32)c->rem.port) {
                    entry = &queue[i];
                    break;
                }
            }

            // add to queue if not present
            if (entry == NULL) {
                if (free) {
                    printf("added to queue\n");
                    memcpy(&free->address.public_ip, c->rem.ip, 4);
                    free->address.public_port = (U32)c->rem.port;
                    free->address.local_ip = udp->queue.local_ip;
                    free->address.local_port = udp->queue.local_port;
                    entry = free;
                }
                else {
                    printf("queue full\n");
                    // err: queue full 
                    resp.event = UDP_ERROR;
                    mg_send(c, &resp, sizeof(resp));
                    return;
                }
            }

            entry->latest_queue_time = queue_time;

            // TEMP: connect players
            {
                QueueEntry *a = NULL;
                QueueEntry *b = NULL;
                U32 i = 0;
                while (i < countof(queue)) {
                    for (; i < countof(queue); ++i) {
                        if (queue[i].target_address.public_ip == 0 && queue[i].address.public_ip != 0) {
                            a = &queue[i];
                            i += 1;
                            break;
                        }
                    }
                    for (; i < countof(queue); ++i) {
                        if (queue[i].target_address.public_ip == 0 && queue[i].address.public_ip != 0) {
                            b = &queue[i];
                            i += 1;

                            printf("connecting slots %li %li\n", a-queue, b-queue);
                            a->target_address = b->address;
                            b->target_address = a->address;
                            a = NULL;
                            b = NULL;

                            break;
                        }
                    }
                }
            }

            // send target peer back to client
            if (entry->target_address.public_ip) {
                printf("send peer back\n");
                assert(UDP_CONNECT == 4)
                resp.event = UDP_CONNECT;
                resp.connect.peer = entry->target_address;
                mg_send(c, &resp, sizeof(resp));
                memset(entry, 0, sizeof(*entry));
            }
        }
    }
}

void ev_handler(struct mg_connection *c, int ev, void *ev_data) {
    if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *) ev_data;
        
        mg_print_str("URI: ", hm->uri);
        
        if (mg_match(hm->method, mg_str("GET"), NULL)) {
            struct mg_http_serve_opts opts = { .root_dir = "web_root" };
            mg_http_serve_dir(c, hm, &opts);
        }
        else if (mg_match(hm->method, mg_str("POST"), NULL)) {
            if (mg_match(hm->uri, mg_str("/find-clips"), NULL)) {
                Str tags_str = mg_http_var(hm->body, mg_str("tags"));
                Str search_idx_str = mg_http_var(hm->body, mg_str("idx"));
                Str rev_str = mg_http_var(hm->body, mg_str("rev"));
                Str embeds_str = mg_http_var(hm->body, mg_str("embeds"));
                bool reverse_search = rev_str.len != 0;
                bool embeds = str_eq(embeds_str, ConstStr("true"));

                EntrySearch search = { 0 };
                U32 idx[TAG_MAX];
                U32 idx_count = (U32)split_idx(search_idx_str, idx);
                for (USize i = 0; i < idx_count; ++i)
                    search.tag_search_idx[i] = idx[i];

                Str tags_str_decoded = mg_strdup(tags_str);
                Str tags[TAG_MAX];
                decode_uri(&tags_str_decoded);
                USize tag_count = split_tags(tags_str_decoded, tags);
                if (tag_count > TAG_MAX) {
                    reply_error("Too many tags.");
                    reply_send(c);
                    return;
                }
                for (USize i = 0; i < tag_count; ++i) {
                    Str tag = tags[i];
                    make_lowercase(tag);
                    
                    if (invalid_tag(tag)) {
                        reply_error("Invalid tag. Tags must only contain letters, digits, and underscores.");
                        reply_send(c);
                        return;
                    }
                    
                    if (tag.len > TAG_LEN_MAX) {
                        reply_error("Tag is too long.");
                        reply_send(c);
                        return;
                    }

                    search_tag(&search, tag);
                }
                
                reply_clips(&search, reverse_search, embeds);
                mg_free(tags_str_decoded.buf);
                reply_headers_push_const("Hx-Push-Url: /clips/?");
                
                {
                    U32 *idx_given = idx;
                    U32 idx_given_count = idx_count;
                    
                    if (reverse_search)
                        reply_headers_push_const("idx-b=");
                    else
                        reply_headers_push_const("idx-a=");

                    for (USize i = 0; i < idx_given_count; ++i) {
                        if (i) reply_headers_push_const("-");
                        reply_headers_push_uint_hex(idx_given[i]);
                    }
                }

                {
                    U32 *idx_new = search.tag_search_idx;
                    U32 idx_new_count = search.tag_count;
                    if (idx_new_count == 0) idx_new_count = 1;

                    if (reverse_search)
                        reply_headers_push_const("&idx-a=");
                    else
                        reply_headers_push_const("&idx-b=");

                    for (USize i = 0; i < idx_new_count; ++i) {
                        if (i) reply_headers_push_const("-");
                        reply_headers_push_uint_hex(idx_new[i]);
                    }
                }

                if (tag_count) {
                    reply_headers_push_const("&tags=");
                    reply_headers_push_slice(tags_str.buf, tags_str.len);
                }
                
                reply_headers_push_const("\r\n");
                
                reply_clear_error();
                reply_send(c);
            }
            else if (mg_match(hm->uri, mg_str("/post-clip"), NULL)) {
                Str title = mg_http_var(hm->body, mg_str("title"));
                Str link = mg_http_var(hm->body, mg_str("link"));
                Str tags_str = mg_http_var(hm->body, mg_str("tags"));
    
                if (title.len == 0) {
                    reply_error("Post must have a title.");
                    reply_send(c);
                    return;
                }
                
                for (USize i = 0; i < title.len; ++i) {
                    if (title.buf[i] == 0) {
                        reply_error("Title cannot contain null bytes.");
                        reply_send(c);
                        return;
                    }
                }

                if (link.len == 0) {
                    reply_error("Post must have a link.");
                    reply_send(c);
                    return;
                }
                
                if (tags_str.len == 0) {
                    reply_error("Post is untagged.");
                    reply_send(c);
                    return;
                }
                
                decode_uri(&title);
                decode_uri(&link);
                decode_uri(&tags_str);
                if (possible_xss_in_link(link)) {
                    reply_error("Link must start with http:// or https:// and contain only valid URL characters.");
                    reply_send(c);
                    return;
                }

                Str tags[TAG_MAX];
                USize tag_count = split_tags(tags_str, tags);
                if (tag_count > TAG_MAX) {
                    reply_error("Too many tags.");
                    reply_send(c);
                    return;
                }
                for (USize i = 0; i < tag_count; ++i) {
                    Str tag = tags[i];
                    make_lowercase(tag);
                    
                    if (invalid_tag(tag)) {
                        reply_error("Invalid tag. Tags must only contain letters, digits, and underscores.");
                        reply_send(c);
                        return;
                    }
                    
                    if (tag.len > TAG_LEN_MAX) {
                        reply_error("Tag is too long.");
                        reply_send(c);
                        return;
                    }
                }
                
                // construct_metadata
                const char *err = construct_metadata(title, link, tags, tag_count);
                if (err) {
                    reply_error(err);
                    reply_send(c);
                    return;
                }

                reply_clear_error();
                reply_send(c);
            }
            else if (mg_match(hm->uri, mg_str("/tag-autocomplete"), NULL)) {
                Str prefix = mg_http_var(hm->body, mg_str("tag-prefix"));
                make_lowercase(prefix);
                AutoCompleteLookup ac = tag_autocomplete(prefix);
                
                for (U32 i = 0; i < ac.count; ++i) {
                    reply_push_const("<button class=autocomplete-item type=\"button\" onclick=\"tag_autocomplete(this);\">");
                        reply_push_const("<div class=autocomplete-tag>");
                            reply_push_slice(prefix.buf, prefix.len);
                            reply_push(ac.tag_names[i]);
                        reply_push_const("</div>");
                        reply_push_const("<div class=autocomplete-count>");
                            reply_push_uint(ac.tag_table_sizes[i]);
                        reply_push_const("</div>");
                    reply_push_const("</button>");
                }
                
                reply_send(c);
            }
            else if (mg_match(hm->uri, mg_str("/report-clip"), NULL)) {
                Str meta_idx_str = mg_http_var(hm->body, mg_str("meta-idx"));
                MetaIdx meta_idx = parse_uint_hex(meta_idx_str);
                Str unreport = mg_http_var(hm->body, mg_str("unreport"));
                
                Str reason_str = mg_http_var(hm->body, mg_str("reason"));
                int reason;
                if (str_eq(reason_str, ConstStr("spam"))) {
                    reason = REPORT_SPAM;
                } else if (str_eq(reason_str, ConstStr("duplicate"))) {
                    reason = REPORT_DUPLICATE;
                } else if (str_eq(reason_str, ConstStr("error"))) {
                    reason = REPORT_ERROR;
                } else {
                    reason = REPORT_NONE;
                }

                if (reason != REPORT_NONE) {
                    if (unreport.len) {
                        unreport_clip(meta_idx, reason);
                        printf("unreported %x (%.*s)\n", meta_idx, (int)reason_str.len, reason_str.buf);
                    } else {
                        report_clip(meta_idx, reason);
                        printf("reported %x (%.*s)\n", meta_idx, (int)reason_str.len, reason_str.buf);
                    }
                }

                reply_clear_error();
                reply_send(c);
            }
            
            #ifdef TEST
                else if (mg_match(hm->uri, mg_str("/populate"), NULL)) {
                    create_entries(1 << 12, 32);
                    printf("populating");
                    reply_clear_error();
                    reply_send(c);
                }
            #endif
        }
    }
    else if (ev == MG_EV_ERROR) {
        printf("Server error: %s\n", (char *) ev_data);
    }
    else if (ev == MG_EV_ACCEPT && c->is_tls) {
        struct mg_tls_opts opts = {
            .cert = mg_file_read(&mg_fs_posix, "/etc/letsencrypt/live/melee.cool/fullchain.pem"),
            .key = mg_file_read(&mg_fs_posix, "/etc/letsencrypt/live/melee.cool/privkey.pem"),
        };
        mg_tls_init(c, &opts);
    }
}

// populate for testing
__attribute__((unused))
static void create_entries(U32 count, U32 tag_count) {
    char meta[META_MAX] = { 0,  'e', 0, 0, 0, 0, 0, 0, 0, 0, 0,  'l', 0};
    U32 rng = 0x67236;
    
    char tags[TAG_MAX][3];
    
    for (U32 i = 0; i < count; ++i) {
        U32 n = i;
        for (U32 j = 0; j < 8; ++j) { 
            meta[2 + j] = 'a' + (char)(n >> 28);
            n <<= 4;
        }
        
        for (U32 j = 0; j < tag_count; ++j) {
            rng = hash_bytes((void*)&rng, sizeof(rng));
            tags[j][0] = 'a' + (char)((rng >> 4) & 0xf);
            tags[j][1] = 'a' + (char)((rng >> 8) & 0xf);
            tags[j][2] = 'a' + (char)((rng >> 12) & 0xf);
            
            meta[13 + j*4 + 0] = tags[j][0];
            meta[13 + j*4 + 1] = tags[j][1];
            meta[13 + j*4 + 2] = tags[j][2];
            meta[13 + j*4 + 3] = '\n';
        }
        
        // EntryIdx entry = create_entry(metadata);

        USize len = 13 + tag_count*4;
        Str metadata = { meta, len };
        MetaIdx entry = create_entry(metadata);
        for (U32 j = 0; j < tag_count; ++j)
            tag_entry(entry, (Str) { tags[j], 3 });
    }
}

int main(void) {
    #ifdef TEST
        system("rm -rf clips");

        mg_log_set(MG_LL_ERROR);
        int pid = fork();
        if (pid == 0) {
            test();
            kill(0, SIGKILL);
            return 0;
        }
    #endif

    timer_start();
    init_clip_tables();
    timer_elapsed("init clip tables");
    
    timer_start();
    // create_entries(1 << 10, 8);
    timer_elapsed("create entries");
    
    reply.buf = calloc(REPLY_SIZE, 1);
    
    reply_headers.buf = calloc(REPLY_SIZE, 1);
    memcpy(reply_headers.buf, default_reply_headers, sizeof(default_reply_headers)-1);
    reply_headers.len = sizeof(default_reply_headers)-1;

    struct mg_mgr mgr;
    mg_mgr_init(&mgr);
    mg_log_set(MG_LL_ERROR);
    
    mg_listen(&mgr, "udp://0.0.0.0:5000", ev_handler_udp, NULL);
    mg_http_listen(&mgr, "http://0.0.0.0:8000", ev_handler, NULL);
    mg_http_listen(&mgr, "http://0.0.0.0:80", ev_handler, NULL);
    mg_http_listen(&mgr, "https://0.0.0.0:443", ev_handler, NULL);
    
    while (true)
        mg_mgr_poll(&mgr, -1);
    mg_mgr_free(&mgr);
    
    return 0;
}

