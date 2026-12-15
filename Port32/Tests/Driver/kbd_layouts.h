/*
 * kbd_layouts.h -- the keyboards of the 16-bit build, for test_kbd.c.
 *
 * LAYOUT(geode, device name) for each keyboard geode (Driver/Keyboard/
 * CMakeLists.txt), and the rows of its expectation table: the characters of
 * up to 14 keys, unshifted and shifted, as the asm driver's map has them.
 *
 * Regenerate (gawk) from the worktree root when a layout is added: for each
 * geode of Driver/Keyboard/CMakeLists.txt print
 *	static const LayoutRow rows_<geode>[] = {
 *	  <gawk -f Port32/tools/kmaprows.awk Driver/Keyboard/<dir>/<kmap>.def>
 *	};
 * (the U.S. map, kmapUS.def, is in the old one-line format: its rows are
 * written by hand), then the LAYOUTS list of LAYOUT(<geode>, "<device>").
 * kmaprows.awk is a reader of its own of the kmap*.def, not Tools/kmapgen,
 * so the test checks kmapgen's tables.
 */

static const LayoutRow rows_kbd[] = {
    { 0x02, '1', '!' },
    { 0x10, 'q', 'Q' },
    { 0x15, 'y', 'Y' },
    { 0x1a, '[', '{' },
    { 0x1b, ']', '}' },
    { 0x27, ';', ':' },
    { 0x29, '`', '~' },
    { 0x2b, '\\', '|' },
    { 0x2c, 'z', 'Z' },
    { 0x33, ',', '<' },
    { 0x34, '.', '>' },
    { 0x35, '/', '?' },
};

static const LayoutRow rows_kbd_dvrk[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SNG_QUOTE, C_QUOTE },
    { 0x15, C_SMALL_F, C_CAP_F },
    { 0x1a, C_SLASH, C_QUESTION_MARK },
    { 0x1b, C_EQUAL, C_PLUS },
    { 0x27, C_SMALL_S, C_CAP_S },
    { 0x28, C_MINUS, C_UNDERSCORE },
    { 0x29, C_BACKQUOTE, C_ASCII_TILDE },
    { 0x2b, C_BACKSLASH, C_VERTICAL_BAR },
    { 0x2c, C_SEMICOLON, C_COLON },
    { 0x33, C_SMALL_W, C_CAP_W },
    { 0x34, C_SMALL_V, C_CAP_V },
    { 0x35, C_SMALL_Z, C_CAP_Z },
};

static const LayoutRow rows_t1000[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LEFT_BRACKET, C_LEFT_BRACE },
    { 0x1b, C_RIGHT_BRACKET, C_RIGHT_BRACE },
    { 0x27, C_SEMICOLON, C_COLON },
    { 0x28, C_SNG_QUOTE, C_QUOTE },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_LESS_THAN },
    { 0x34, C_PERIOD, C_GREATER_THAN },
    { 0x35, C_SLASH, C_QUESTION_MARK },
};

static const LayoutRow rows_kbdb_cf[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LEFT_BRACKET, C_LEFT_BRACE },
    { 0x1b, C_RIGHT_BRACKET, C_RIGHT_BRACE },
    { 0x27, C_SEMICOLON, C_COLON },
    { 0x2b, C_BACKSLASH, C_VERTICAL_BAR },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_LESS_THAN },
    { 0x34, C_PERIOD, C_GREATER_THAN },
    { 0x35, C_SLASH, C_QUESTION_MARK },
    { 0x56, C_GUILLEDBLLEFT, C_GUILLEDBLRIGHT },
};

static const LayoutRow rows_kbd_csa[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1b, C_LC_CEDILLA, C_UC_CEDILLA },
    { 0x27, C_SEMICOLON, C_COLON },
    { 0x28, C_LE_GRAVE, C_UE_GRAVE },
    { 0x29, C_SLASH, C_BACKSLASH },
    { 0x2b, C_LA_GRAVE, C_UA_GRAVE },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SNG_QUOTE },
    { 0x34, C_PERIOD, C_QUOTE },
    { 0x35, C_LE_ACUTE, C_UE_ACUTE },
    { 0x56, C_LU_GRAVE, C_UU_GRAVE },
};

static const LayoutRow rows_kbde_cf[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x27, C_SEMICOLON, C_COLON },
    { 0x29, C_NUMBER_SIGN, C_VERTICAL_BAR },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SNG_QUOTE },
    { 0x34, C_PERIOD, C_PERIOD },
    { 0x35, C_LE_ACUTE, C_UE_ACUTE },
    { 0x56, C_GUILLEDBLLEFT, C_GUILLEDBLRIGHT },
};

static const LayoutRow rows_kbde_df[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LA_RING, C_UA_RING },
    { 0x27, C_L_AE, C_U_AE },
    { 0x28, C_LO_SLASH, C_UO_SLASH },
    { 0x29, C_PARAGRAPH, C_SECTION },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
};

static const LayoutRow rows_kbdn_df[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LA_RING, C_UA_RING },
    { 0x27, C_L_AE, C_U_AE },
    { 0x28, C_LO_SLASH, C_UO_SLASH },
    { 0x29, C_LESS_THAN, C_GREATER_THAN },
    { 0x2b, C_SNG_QUOTE, C_ASTERISK },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
};

static const LayoutRow rows_kbde_be[] = {
    { 0x02, C_AMPERSAND, C_ONE },
    { 0x10, C_SMALL_A, C_CAP_A },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1b, C_DOLLAR_SIGN, C_ASTERISK },
    { 0x27, C_SMALL_M, C_CAP_M },
    { 0x28, C_LU_GRAVE, C_PERCENT },
    { 0x29, C_TWO, C_THREE },
    { 0x2b, C_L_MU, C_STERLING },
    { 0x2c, C_SMALL_W, C_CAP_W },
    { 0x33, C_SEMICOLON, C_PERIOD },
    { 0x34, C_COLON, C_SLASH },
    { 0x35, C_EQUAL, C_PLUS },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbde_fr[] = {
    { 0x02, C_AMPERSAND, C_ONE },
    { 0x10, C_SMALL_A, C_CAP_A },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1b, C_DOLLAR_SIGN, C_STERLING },
    { 0x27, C_SMALL_M, C_CAP_M },
    { 0x28, C_LU_GRAVE, C_PERCENT },
    { 0x29, C_TWO, C_NOTEQUAL },
    { 0x2b, C_ASTERISK, C_L_MU },
    { 0x2c, C_SMALL_W, C_CAP_W },
    { 0x33, C_SEMICOLON, C_PERIOD },
    { 0x34, C_COLON, C_SLASH },
    { 0x35, C_EXCLAMATION, C_SECTION },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbdn_fr[] = {
    { 0x02, C_AMPERSAND, C_ONE },
    { 0x10, C_SMALL_A, C_CAP_A },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1b, C_DOLLAR_SIGN, C_ASTERISK },
    { 0x27, C_SMALL_M, C_CAP_M },
    { 0x28, C_LU_GRAVE, C_PERCENT },
    { 0x29, C_L_MU, C_STERLING },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_W, C_CAP_W },
    { 0x33, C_SEMICOLON, C_PERIOD },
    { 0x34, C_COLON, C_SLASH },
    { 0x35, C_EQUAL, C_PLUS },
    { 0x56, C_LOGO, C_LOGO },
};

static const LayoutRow rows_kps1_fr[] = {
    { 0x02, C_AMPERSAND, C_ONE },
    { 0x10, C_SMALL_A, C_CAP_A },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1b, C_DOLLAR_SIGN, C_ASTERISK },
    { 0x27, C_SMALL_M, C_CAP_M },
    { 0x28, C_LU_GRAVE, C_PERCENT },
    { 0x29, C_TWO, C_THREE },
    { 0x2b, C_L_MU, C_STERLING },
    { 0x2c, C_SMALL_W, C_CAP_W },
    { 0x33, C_SEMICOLON, C_PERIOD },
    { 0x34, C_COLON, C_SLASH },
    { 0x35, C_EQUAL, C_PLUS },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbde_sf[] = {
    { 0x02, C_ONE, C_PLUS },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Z, C_CAP_Z },
    { 0x1a, C_LE_GRAVE, C_LU_DIERESIS },
    { 0x27, C_LE_ACUTE, C_LO_DIERESIS },
    { 0x28, C_LA_GRAVE, C_LA_DIERESIS },
    { 0x29, C_SECTION, C_DEGREE },
    { 0x2b, C_DOLLAR_SIGN, C_STERLING },
    { 0x2c, C_SMALL_Y, C_CAP_Y },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbde_gr[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Z, C_CAP_Z },
    { 0x1a, C_LU_DIERESIS, C_UU_DIERESIS },
    { 0x1b, C_PLUS, C_ASTERISK },
    { 0x27, C_LO_DIERESIS, C_UO_DIERESIS },
    { 0x28, C_LA_DIERESIS, C_UA_DIERESIS },
    { 0x29, C_ASCII_CIRCUMFLEX, C_DEGREE },
    { 0x2b, C_NUMBER_SIGN, C_SNG_QUOTE },
    { 0x2c, C_SMALL_Y, C_CAP_Y },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbdn_gr[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Z, C_CAP_Z },
    { 0x1a, C_LU_DIERESIS, C_UU_DIERESIS },
    { 0x1b, C_PLUS, C_ASTERISK },
    { 0x27, C_LO_DIERESIS, C_UO_DIERESIS },
    { 0x28, C_LA_DIERESIS, C_UA_DIERESIS },
    { 0x29, C_NUMBER_SIGN, C_ASCII_CIRCUMFLEX },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_Y, C_CAP_Y },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LOGO, C_LOGO },
};

static const LayoutRow rows_kbde_sg[] = {
    { 0x02, C_ONE, C_PLUS },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Z, C_CAP_Z },
    { 0x1a, C_LU_DIERESIS, C_LE_GRAVE },
    { 0x27, C_LO_DIERESIS, C_LE_ACUTE },
    { 0x28, C_LA_DIERESIS, C_LA_GRAVE },
    { 0x29, C_SECTION, C_DEGREE },
    { 0x2b, C_DOLLAR_SIGN, C_STERLING },
    { 0x2c, C_SMALL_Y, C_CAP_Y },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbdn_sg[] = {
    { 0x02, C_ONE, C_PLUS },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Z, C_CAP_Z },
    { 0x1a, C_LU_DIERESIS, C_LE_GRAVE },
    { 0x27, C_LO_DIERESIS, C_LE_ACUTE },
    { 0x28, C_LA_DIERESIS, C_LA_GRAVE },
    { 0x29, C_LESS_THAN, C_GREATER_THAN },
    { 0x2b, C_DOLLAR_SIGN, C_STERLING },
    { 0x2c, C_SMALL_Y, C_CAP_Y },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LOGO, C_LOGO },
};

static const LayoutRow rows_kbde_it[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LE_GRAVE, C_LE_ACUTE },
    { 0x1b, C_PLUS, C_ASTERISK },
    { 0x27, C_LO_GRAVE, C_LC_CEDILLA },
    { 0x28, C_LA_GRAVE, C_DEGREE },
    { 0x29, C_BACKSLASH, C_VERTICAL_BAR },
    { 0x2b, C_LU_GRAVE, C_SECTION },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbdn_it[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LE_GRAVE, C_LE_ACUTE },
    { 0x1b, C_PLUS, C_ASTERISK },
    { 0x27, C_LO_GRAVE, C_LC_CEDILLA },
    { 0x28, C_LA_GRAVE, C_DEGREE },
    { 0x29, C_BACKSLASH, C_VERTICAL_BAR },
    { 0x2b, C_LU_GRAVE, C_SECTION },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbde_no[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LA_RING, C_UA_RING },
    { 0x27, C_LO_SLASH, C_UO_SLASH },
    { 0x28, C_L_AE, C_U_AE },
    { 0x29, C_VERTICAL_BAR, C_SECTION },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
};

static const LayoutRow rows_kbdn_no[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LA_RING, C_UA_RING },
    { 0x27, C_LO_SLASH, C_UO_SLASH },
    { 0x28, C_L_AE, C_U_AE },
    { 0x29, C_LESS_THAN, C_GREATER_THAN },
    { 0x2b, C_SNG_QUOTE, C_ASTERISK },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
};

static const LayoutRow rows_kbde_po[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_PLUS, C_ASTERISK },
    { 0x27, C_LC_CEDILLA, C_UC_CEDILLA },
    { 0x28, C_ORDMASCULINE, C_ORDFEMININE },
    { 0x29, C_BACKSLASH, C_VERTICAL_BAR },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbde_sp[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1b, C_PLUS, C_ASTERISK },
    { 0x27, C_LN_TILDE, C_UN_TILDE },
    { 0x29, C_ORDMASCULINE, C_ORDFEMININE },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LC_CEDILLA, C_UC_CEDILLA },
};

static const LayoutRow rows_kbdn_sp[] = {
    { 0x02, C_ONE, C_EXCLAMDOWN },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x27, C_LN_TILDE, C_UN_TILDE },
    { 0x28, C_SEMICOLON, C_COLON },
    { 0x29, C_LESS_THAN, C_GREATER_THAN },
    { 0x2b, C_LC_CEDILLA, C_UC_CEDILLA },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_SNG_QUOTE, C_QUESTION_MARK },
    { 0x34, C_PERIOD, C_EXCLAMATION },
    { 0x35, C_COMMA, C_QUOTE },
};

static const LayoutRow rows_kbde_sv[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LA_RING, C_UA_RING },
    { 0x27, C_LO_DIERESIS, C_UO_DIERESIS },
    { 0x28, C_LA_DIERESIS, C_UA_DIERESIS },
    { 0x29, C_SECTION, C_FRACTION },
    { 0x2b, C_SNG_QUOTE, C_ASTERISK },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_LESS_THAN, C_GREATER_THAN },
};

static const LayoutRow rows_kbdn_sv[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LA_RING, C_UA_RING },
    { 0x27, C_LO_DIERESIS, C_UO_DIERESIS },
    { 0x28, C_LA_DIERESIS, C_UA_DIERESIS },
    { 0x29, C_SECTION, C_FRACTION },
    { 0x2b, C_LESS_THAN, C_GREATER_THAN },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_SEMICOLON },
    { 0x34, C_PERIOD, C_COLON },
    { 0x35, C_MINUS, C_UNDERSCORE },
    { 0x56, C_SNG_QUOTE, C_ASTERISK },
};

static const LayoutRow rows_kbdt_sv[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_MINUS, C_UNDERSCORE },
    { 0x27, C_COMMA, C_SEMICOLON },
    { 0x28, C_PERIOD, C_COLON },
    { 0x29, C_SECTION, C_FRACTION },
    { 0x2b, C_GREATER_THAN, C_LESS_THAN },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_LA_RING, C_UA_RING },
    { 0x34, C_LA_DIERESIS, C_UA_DIERESIS },
    { 0x35, C_LO_DIERESIS, C_UO_DIERESIS },
    { 0x56, C_PERIOD, C_ASTERISK },
};

static const LayoutRow rows_kbde_uk[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LEFT_BRACKET, C_LEFT_BRACE },
    { 0x1b, C_RIGHT_BRACKET, C_RIGHT_BRACE },
    { 0x27, C_SEMICOLON, C_COLON },
    { 0x28, C_SNG_QUOTE, C_AT_SIGN },
    { 0x29, C_BACKQUOTE, C_LOGICAL_NOT },
    { 0x2b, C_NUMBER_SIGN, C_ASCII_TILDE },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_LESS_THAN },
    { 0x34, C_PERIOD, C_GREATER_THAN },
    { 0x35, C_SLASH, C_QUESTION_MARK },
    { 0x56, C_BACKSLASH, C_VERTICAL_BAR },
};

static const LayoutRow rows_kbdn_uk[] = {
    { 0x02, C_ONE, C_EXCLAMATION },
    { 0x10, C_SMALL_Q, C_CAP_Q },
    { 0x15, C_SMALL_Y, C_CAP_Y },
    { 0x1a, C_LEFT_BRACKET, C_LEFT_BRACE },
    { 0x1b, C_RIGHT_BRACKET, C_RIGHT_BRACE },
    { 0x27, C_SEMICOLON, C_COLON },
    { 0x28, C_SNG_QUOTE, C_AT_SIGN },
    { 0x29, C_BACKSLASH, C_VERTICAL_BAR },
    { 0x2b, C_NUMBER_SIGN, C_ASCII_TILDE },
    { 0x2c, C_SMALL_Z, C_CAP_Z },
    { 0x33, C_COMMA, C_LESS_THAN },
    { 0x34, C_PERIOD, C_GREATER_THAN },
    { 0x35, C_SLASH, C_QUESTION_MARK },
    { 0x56, C_BACKSLASH, C_VERTICAL_BAR },
};

#define LAYOUTS \
    LAYOUT(kbd, "U.S. Keyboard") \
    LAYOUT(kbd_dvrk, "Dvorak Keyboard") \
    LAYOUT(t1000, "Tandy 1000 Keyboard") \
    LAYOUT(kbdb_cf, "Bilingual Canadian Keyboard") \
    LAYOUT(kbd_csa, "CAN/CSA-Z243.200-91 Keyboard") \
    LAYOUT(kbde_cf, "French Canadian Keyboard") \
    LAYOUT(kbde_df, "Danish Extended Keyboard") \
    LAYOUT(kbdn_df, "Danish Keyboard") \
    LAYOUT(kbde_be, "Belgian Extended Keyboard") \
    LAYOUT(kbde_fr, "French Extended Keyboard") \
    LAYOUT(kbdn_fr, "French Keyboard") \
    LAYOUT(kps1_fr, "French PS/1 Keyboard") \
    LAYOUT(kbde_sf, "Swiss-French Extended Keyboard") \
    LAYOUT(kbde_gr, "German Extended Keyboard") \
    LAYOUT(kbdn_gr, "German Keyboard") \
    LAYOUT(kbde_sg, "Swiss-German Extended Keyboard") \
    LAYOUT(kbdn_sg, "Swiss-German Keyboard") \
    LAYOUT(kbde_it, "Italian Extended Keyboard") \
    LAYOUT(kbdn_it, "Italian Keyboard") \
    LAYOUT(kbde_no, "Norwegian Extended Keyboard") \
    LAYOUT(kbdn_no, "Norwegian Keyboard") \
    LAYOUT(kbde_po, "Portuguese Extended Keyboard") \
    LAYOUT(kbde_sp, "Spanish Extended Keyboard") \
    LAYOUT(kbdn_sp, "Spanish Keyboard") \
    LAYOUT(kbde_sv, "Swedish Extended Keyboard") \
    LAYOUT(kbdn_sv, "Swedish Keyboard") \
    LAYOUT(kbdt_sv, "Swedish Typewriter") \
    LAYOUT(kbde_uk, "UK Extended Keyboard") \
    LAYOUT(kbdn_uk, "UK Keyboard") \

