// Flecha Programming Language
// Copyright (c) 2024 J. A. C. Buschinelli - Flecha
// This code is licensed under the MIT License. See LICENSE for details.

#ifndef FLECHA_TOKENTYPE_HPP
#define FLECHA_TOKENTYPE_HPP

enum class TokenType {
    // Primitive types
    I8,
    I16,
    I32,
    I64,
    ISize,
    U8,
    U16,
    U32,
    U64,
    USize,
    F32,
    F64,
    Char,
    Bool,
    Void,
    String,
    StringView,

    // Operators
    Assign,
    FatArrow,
    DeclareAssign,
    Add,
    AddAssign,
    Increment,
    Sub,
    SubAssign,
    Decrement,
    Mul,
    MulAssign,
    Div,
    DivAssign,
    Mod,
    Xor,
    XorAssign,
    BitOr,
    BitNot,
    ShiftLeft,
    ShiftRight,
    Bang,
    Question,
    Equal,
    NotEqual,
    StrictEqual,
    StrictNotEqual,
    Ampersand,
    RawAddress,  // Parser-composed &raw operator; raw remains contextual.
    And,
    Or,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,

    // Punctuation
    LParen,
    RParen,
    LBracket,
    RBracket,
    LCurly,
    RCurly,
    Comma,
    Dot,
    Ellipsis,
    Arrow,
    LeftArrow,
    Scope,
    Colon,
    SemiColon,
    Hash,
    At,

    // Keywords
    Module,
    Test,
    Enum,
    TypeSet,
    Decoration,
    Behavior,
    Structure,
    Interface,
    Private,
    Protected,
    Override,
    Virtual,
    Default,
    Final,
    Build,
    Func,
    Once,
    Unsafe,
    Async,
    Shoot,
    Try,
    Peek,
    Export,
    Quiver,
    Extern,
    Inline,
    NoInline,
    Comptime,
    Return,
    Defer,
    Yield,
    If,
    Match,
    Else,
    Also,
    While,
    For,
    Loop,
    Range,
    Proceed,
    Break,
    JumpTo,
    Error,
    Own,
    Lend,
    Const,
    ConstPtr,
    ConstRef,
    Volatile,
    As,

    // Built-in constants
    None,
    Null,
    True,
    False,

    // Identifiers
    Identifier,
    NumberLiteral,
    FloatLiteral,
    StringLiteral,
    CharLiteral,
    // A complete `foreign <language> { ... }` raw source unit. Its value is
    // encoded by the tokenizer and decoded by the parser; foreign contents are
    // deliberately never tokenized as Flecha.
    ForeignBlock,

    // End of file
    EOF_TOKEN,

    // No Token
    NoToken,

    // Invalid source retained for error recovery
    Invalid
};

#endif  // FLECHA_TOKENTYPE_HPP
