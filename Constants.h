#ifndef CONSTANTS_H
#define CONSTANTS_H

enum TokenId 
{
    EPSILON  = 0,
    DOLLAR   = 1,
    t_ID = 2,
    t_SINGLE_LINE_COMMENT = 3,
    t_MULTI_LINE_COMMENT = 4,
    t_IF = 5,
    t_THEN = 6,
    t_ELSE = 7,
    t_END = 8,
    t_OUTPUT = 9,
    t_INPUT = 10,
    t_TOKEN_INT = 11,
    t_TOKEN_FLOAT = 12,
    t_TOKEN_BOOL = 13,
    t_TOKEN_CHAR = 14,
    t_TOKEN_DOUBLE = 15,
    t_TOKEN_STRING = 16,
    t_TOKEN_VOID = 17,
    t_TRUE = 18,
    t_FALSE = 19,
    t_WHILE = 20,
    t_FOR = 21,
    t_DO = 22,
    t_RETURN = 23,
    t_PROC = 24,
    t_MAIOR = 25,
    t_MENOR = 26,
    t_MAIOR_IGUAL = 27,
    t_MENOR_IGUAL = 28,
    t_IGUAL_RELACIONAL = 29,
    t_DIFERENTE = 30,
    t_IGUAL = 31,
    t_AND = 32,
    t_OR = 33,
    t_NOT = 34,
    t_BIT_SHIFT_RIGHT = 35,
    t_BIT_SHIFT_LEFT = 36,
    t_BIT_AND = 37,
    t_BIT_OR = 38,
    t_BIT_NOT = 39,
    t_BIT_XOR = 40,
    t_ADD = 41,
    t_SUB = 42,
    t_MUL = 43,
    t_DIV = 44,
    t_MOD = 45,
    t_INTEGER_DECIMAL = 46,
    t_INTEGER_BINARY = 47,
    t_INTEGER_HEX = 48,
    t_FLOAT = 49,
    t_STRING = 50,
    t_CHAR = 51,
    t_COMMA = 52,
    t_DOT = 53,
    t_SEMICOLON = 54,
    t_COLON = 55,
    t_LEFT_BRACE = 56,
    t_RIGHT_BRACE = 57,
    t_LEFT_BRACKET = 58,
    t_RIGHT_BRACKET = 59,
    t_LEFT_PARENTHESES = 60,
    t_RIGHT_PARENTHESES = 61
};

const int STATES_COUNT = 51;

extern int SCANNER_TABLE[STATES_COUNT][256];

extern int TOKEN_STATE[STATES_COUNT];

extern int SPECIAL_CASES_INDEXES[63];

extern const char *SPECIAL_CASES_KEYS[20];

extern int SPECIAL_CASES_VALUES[20];

extern const char *SCANNER_ERROR[STATES_COUNT];

const int FIRST_SEMANTIC_ACTION = 126;

const int SHIFT  = 0;
const int REDUCE = 1;
const int ACTION = 2;
const int ACCEPT = 3;
const int GO_TO  = 4;
const int ERROR  = 5;

extern const int PARSER_TABLE[333][469][2];

extern const int PRODUCTIONS[130][2];

extern const char *PARSER_ERROR[333];

#endif
