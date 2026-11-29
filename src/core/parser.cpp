#include "core/parser.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "core/integer_literal.hpp"

namespace flecha::core {
namespace {

std::unique_ptr<TypeNode> CloneType(const TypeNode& type) {
    std::unique_ptr<TypeNode> result;
    if (type.TypeForm() == TypeKind::Named)
        result = std::make_unique<TypeNode>(
            type.Range(), type.Name(), type.IsConst(), type.QualifierRange());
    else if (type.TypeForm() == TypeKind::Tuple) {
        std::vector<std::unique_ptr<TypeNode>> elements;
        for (const auto& element : type.Elements())
            elements.push_back(CloneType(*element));
        result =
            std::make_unique<TypeNode>(type.Range(), std::move(elements),
                                       type.IsConst(), type.QualifierRange());
    } else if (type.TypeForm() == TypeKind::Primitive)
        result = std::make_unique<TypeNode>(
            type.Range(), type.Type(), type.IsConst(), type.QualifierRange());
    else
        result = std::make_unique<TypeNode>(
            type.Range(), type.TypeForm(), CloneType(*type.Target()),
            type.IsConst(), type.QualifierRange(), type.Length(),
            type.LengthName(), type.LengthRange());
    for (const auto& argument : type.typeArguments)
        result->typeArguments.push_back(CloneType(*argument));
    result->SetContract(type.Contract());
    return result;
}

source::SourceRange EndOfInputRange(const std::vector<Token>& tokens) {
    if (tokens.empty()) {
        const source::SourceLocation origin{};
        return {origin, origin};
    }

    const source::SourceLocation end = tokens.back().range.end;
    return {end, end};
}

}  // namespace

Parser::Parser(std::vector<Token> tokens,
               diagnostics::DiagnosticBag& diagnostics,
               std::string anonymousFunctionPrefix)
    : _tokens(std::move(tokens)),
      _anonymousFunctionPrefix(std::move(anonymousFunctionPrefix)),
      _diagnostics(diagnostics) {
    if (_tokens.empty() || _tokens.back().type != TokenType::EOF_TOKEN) {
        _tokens.emplace_back(TokenType::EOF_TOKEN, "",
                             EndOfInputRange(_tokens));
    }
}

const Token& Parser::Current() const { return Peek(0); }

const Token& Parser::Peek(std::size_t offset) const {
    const std::size_t index = std::min(_position + offset, _tokens.size() - 1);
    return _tokens[index];
}

bool Parser::IsAtEnd() const { return Current().type == TokenType::EOF_TOKEN; }

bool Parser::Check(TokenType type) const { return Current().type == type; }

bool Parser::StartsTopLevelOnlyDeclaration() const {
    switch (Current().type) {
        case TokenType::Module:
        case TokenType::Test:
        case TokenType::Enum:
        case TokenType::TypeSet:
        case TokenType::Behavior:
        case TokenType::Decoration:
        case TokenType::Structure:
        case TokenType::Interface:
        case TokenType::Private:
        case TokenType::Protected:
        case TokenType::Export:
        case TokenType::Quiver:
        case TokenType::Extern:
        case TokenType::Inline:
        case TokenType::NoInline:
        case TokenType::Async:
        case TokenType::Func:
        case TokenType::Once:
        case TokenType::ForeignBlock:
        case TokenType::At:
            return true;
        default:
            return false;
    }
}

bool Parser::IsInferredVariableDeclaration() const {
    return Check(TokenType::Identifier) &&
           Peek(1).type == TokenType::DeclareAssign;
}

bool Parser::IsModuleConstantDeclaration() const {
    if (!Check(TokenType::Const)) return false;
    std::size_t offset = 0;
    if (!ScanType(offset) || Peek(offset).type != TokenType::Identifier)
        return false;
    return Peek(offset + 1).type == TokenType::Assign;
}

const Token& Parser::Advance() {
    const Token& current = Current();
    if (!IsAtEnd()) {
        ++_position;
    }
    return current;
}

bool Parser::Match(TokenType type) {
    if (!Check(type)) {
        return false;
    }
    Advance();
    return true;
}

bool Parser::IsTypeToken(TokenType type) const {
    switch (type) {
        case TokenType::I8:
        case TokenType::I16:
        case TokenType::I32:
        case TokenType::I64:
        case TokenType::ISize:
        case TokenType::U8:
        case TokenType::U16:
        case TokenType::U32:
        case TokenType::U64:
        case TokenType::USize:
        case TokenType::F32:
        case TokenType::F64:
        case TokenType::Bool:
        case TokenType::Char:
        case TokenType::Void:
        case TokenType::String:
        case TokenType::StringView:
        case TokenType::Error:
            return true;
        default:
            return false;
    }
}

bool Parser::StartsType() const {
    // Preserve the contextual raw-address operator before named-type lookahead.
    if (Check(TokenType::Ampersand) && Peek(1).type == TokenType::Identifier &&
        Peek(1).value == "raw")
        return false;
    if (Check(TokenType::Own) || Check(TokenType::Lend) ||
        Check(TokenType::Const) || Check(TokenType::ConstPtr) ||
        Check(TokenType::ConstRef))
        return true;
    std::size_t offset = 0;
    for (;;) {
        const TokenType token = Peek(offset).type;
        if (token == TokenType::Mul || token == TokenType::Ampersand ||
            token == TokenType::Const || token == TokenType::ConstPtr ||
            token == TokenType::ConstRef || token == TokenType::LParen) {
            ++offset;
        } else if (token == TokenType::LBracket) {
            // Look through the bracketed count to distinguish [N]T from an
            // array literal expression, including malformed count syntax.
            ++offset;
            while (Peek(offset).type != TokenType::RBracket) {
                const TokenType next = Peek(offset).type;
                if (next == TokenType::EOF_TOKEN ||
                    next == TokenType::SemiColon || next == TokenType::LCurly ||
                    next == TokenType::RCurly)
                    return false;
                ++offset;
            }
            ++offset;
        } else
            break;
    }
    if (IsTypeToken(Peek(offset).type)) return true;
    offset = 0;
    return ScanType(offset) && Peek(offset).type == TokenType::Identifier;
}

bool Parser::ScanType(std::size_t& offset) const {
    bool pendingGreater = false;
    return ScanType(offset, pendingGreater) && !pendingGreater;
}

TokenType Parser::ScanToken(std::size_t offset, bool pendingGreater) const {
    return pendingGreater ? TokenType::Greater : Peek(offset).type;
}

bool Parser::ScanGreater(std::size_t& offset, bool& pendingGreater) const {
    if (pendingGreater) {
        pendingGreater = false;
        ++offset;
        return true;
    }
    if (Peek(offset).type == TokenType::Greater) {
        ++offset;
        return true;
    }
    if (Peek(offset).type == TokenType::ShiftRight) {
        pendingGreater = true;
        return true;
    }
    return false;
}

bool Parser::ScanType(std::size_t& offset, bool& pendingGreater) const {
    const bool constContract =
        ScanToken(offset, pendingGreater) == TokenType::Const &&
        (Peek(offset + 1).type == TokenType::Own ||
         Peek(offset + 1).type == TokenType::Lend);
    if (constContract) ++offset;
    if (ScanToken(offset, pendingGreater) == TokenType::Own ||
        ScanToken(offset, pendingGreater) == TokenType::Lend)
        ++offset;
    if (!constContract && ScanToken(offset, pendingGreater) == TokenType::Const)
        ++offset;
    const TokenType token = ScanToken(offset, pendingGreater);
    if (token == TokenType::Mul || token == TokenType::Ampersand ||
        token == TokenType::ConstPtr || token == TokenType::ConstRef) {
        ++offset;
        return ScanType(offset, pendingGreater);
    }
    if (token == TokenType::LBracket) {
        ++offset;
        if (Peek(offset).type == TokenType::NumberLiteral) {
            ++offset;
        } else if (Peek(offset).type == TokenType::Identifier) {
            const std::string name = Peek(offset).value;
            ++offset;
            if (_importAliases.contains(name) &&
                Peek(offset).type == TokenType::Scope &&
                Peek(offset + 1).type == TokenType::Identifier)
                offset += 2;
        }
        if (Peek(offset).type != TokenType::RBracket) return false;
        ++offset;
        return ScanType(offset, pendingGreater);
    }
    if (token == TokenType::LParen) {
        ++offset;
        if (!ScanType(offset, pendingGreater)) return false;
        if (Peek(offset).type != TokenType::Comma) return false;
        do {
            ++offset;
            if (Peek(offset).type == TokenType::RParen) break;
            if (!ScanType(offset, pendingGreater)) return false;
        } while (Peek(offset).type == TokenType::Comma);
        if (Peek(offset).type != TokenType::RParen) return false;
        ++offset;
        return true;
    }
    if (IsTypeToken(token) || token == TokenType::Identifier) {
        ++offset;
        if (token == TokenType::Identifier &&
            _importAliases.contains(Peek(offset - 1).value) &&
            Peek(offset).type == TokenType::Scope &&
            Peek(offset + 1).type == TokenType::Identifier)
            offset += 2;
        if (token == TokenType::Identifier &&
            Peek(offset).type == TokenType::Less)
            return ScanTypeArguments(offset, pendingGreater);
        return true;
    }
    return false;
}

bool Parser::ScanTypeArguments(std::size_t& offset) const {
    bool pendingGreater = false;
    return ScanTypeArguments(offset, pendingGreater) && !pendingGreater;
}

bool Parser::ScanTypeArguments(std::size_t& offset,
                               bool& pendingGreater) const {
    if (ScanToken(offset, pendingGreater) != TokenType::Less) return false;
    ++offset;
    if (!ScanType(offset, pendingGreater)) return false;
    while (ScanToken(offset, pendingGreater) == TokenType::Comma) {
        ++offset;
        if (!ScanType(offset, pendingGreater)) return false;
    }
    return ScanGreater(offset, pendingGreater);
}

std::vector<std::unique_ptr<TypeNode>> Parser::ParseTypeArguments() {
    std::vector<std::unique_ptr<TypeNode>> arguments;
    if (!Match(TokenType::Less)) return arguments;
    do {
        auto argument = ParseType();
        if (!argument) break;
        arguments.push_back(std::move(argument));
    } while (Match(TokenType::Comma));
    ConsumeTypeArgumentClose("'>' after type arguments");
    return arguments;
}

std::vector<std::string> Parser::ParseGenericParameters(
    std::map<std::string, std::string>* constraints) {
    std::vector<std::string> parameters;
    if (!Match(TokenType::Less)) return parameters;
    do {
        const auto* parameter =
            Consume(TokenType::Identifier, "type parameter name");
        if (!parameter) break;
        if (std::find(parameters.begin(), parameters.end(), parameter->value) !=
            parameters.end())
            _diagnostics.Report(
                diagnostics::DiagnosticCode::DuplicateDeclaration,
                parameter->range,
                "duplicate generic type parameter '" + parameter->value + "'");
        parameters.push_back(parameter->value);
        if (Match(TokenType::Colon)) {
            const Token* set =
                Consume(TokenType::Identifier, "type-set name after ':'");
            if (!set) break;
            std::string name = set->value;
            if (_importAliases.contains(name) && Match(TokenType::Scope)) {
                const Token* member =
                    Consume(TokenType::Identifier,
                            "type-set declaration after module qualifier");
                if (!member) break;
                name += "::" + member->value;
            }
            if (constraints) (*constraints)[parameter->value] = std::move(name);
        }
    } while (Match(TokenType::Comma));
    ConsumeTypeArgumentClose("'>' after type parameters");
    return parameters;
}

std::vector<NominalParent> Parser::ParseNominalParents(
    std::string_view declarationKind) {
    std::vector<NominalParent> parents;
    if (!Match(TokenType::ShiftLeft)) return parents;

    bool keepParents = true;
    bool expectParent = true;
    bool diagnosed = false;
    while (!Check(TokenType::LCurly) && !IsAtEnd()) {
        if (Check(TokenType::ShiftLeft)) {
            const Token& chained = Advance();
            _diagnostics.Report(
                diagnostics::DiagnosticCode::UnexpectedToken, chained.range,
                std::string(declarationKind) +
                    " headers may contain '<<' only once; chaining is invalid");
            diagnosed = true;
            keepParents = false;
            expectParent = true;
            continue;
        }

        if (!Check(TokenType::Identifier)) {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::ExpectedToken, Current().range,
                "expected an interface name in the parent list");
            diagnosed = true;
            if (Check(TokenType::Comma)) {
                Advance();
                expectParent = true;
                continue;
            }
            break;
        }

        const Token& first = Advance();
        std::string name = first.value;
        source::SourceLocation end = first.range.end;
        if (Match(TokenType::Scope)) {
            const Token* member = Consume(
                TokenType::Identifier, "interface name after module qualifier");
            if (member != nullptr) {
                name += "::" + member->value;
                end = member->range.end;
            }
        }
        if (keepParents)
            parents.push_back(
                {std::move(name), source::SourceRange{first.range.start, end}});
        expectParent = false;

        if (Match(TokenType::Comma)) {
            expectParent = true;
            if (Check(TokenType::LCurly)) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::ExpectedToken, Current().range,
                    "expected an interface name after ',' in the parent list");
                diagnosed = true;
                break;
            }
            continue;
        }
        if (Check(TokenType::ShiftLeft)) continue;
        if (Check(TokenType::LCurly) || IsAtEnd()) break;

        _diagnostics.Report(
            diagnostics::DiagnosticCode::ExpectedToken, Current().range,
            "expected ',' or '{' after interface name in the parent list");
        diagnosed = true;
        expectParent = true;
    }

    if (!diagnosed && parents.empty() && keepParents && expectParent &&
        !Check(TokenType::Comma)) {
        // The specific diagnostic above already covers malformed tokens. An
        // immediate body needs its own non-empty-list diagnostic.
        if (Check(TokenType::LCurly))
            _diagnostics.Report(
                diagnostics::DiagnosticCode::ExpectedToken, Current().range,
                "expected at least one interface name after '<<'");
    }
    return parents;
}

const Token* Parser::Consume(TokenType type, std::string_view expectation) {
    if (Check(type)) {
        return &Advance();
    }

    _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                        Current().range,
                        "expected " + std::string(expectation) + ", found '" +
                            Current().value + "'");
    return nullptr;
}

const Token* Parser::ConsumeTypeArgumentClose(std::string_view expectation) {
    if (!Check(TokenType::ShiftRight))
        return Consume(TokenType::Greater, expectation);

    // A lexer-level `>>` is a shift in expressions, but closes two adjacent
    // generic argument lists in type context. Consume its first byte now and
    // leave a synthetic `>` at the current parser position for the owner.
    const Token combined = Current();
    source::SourceLocation middle = combined.range.start;
    ++middle.offset;
    ++middle.column;
    _splitGreater =
        Token(TokenType::Greater, ">", {combined.range.start, middle});
    _tokens[_position] =
        Token(TokenType::Greater, ">", {middle, combined.range.end});
    return &_splitGreater;
}

void Parser::ReportUnexpectedToken(std::string_view context) {
    const std::string tokenText =
        Current().value.empty() ? "end of file" : "'" + Current().value + "'";
    _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                        Current().range,
                        "unexpected " + tokenText + " " + std::string(context));
}

std::unique_ptr<TypeNode> Parser::ParseType(bool allowOwn, bool allowLend,
                                            bool allowTupleOwners) {
    const bool constContract =
        Check(TokenType::Const) &&
        (Peek(1).type == TokenType::Own || Peek(1).type == TokenType::Lend);
    source::SourceRange contractQualifierRange;
    if (constContract) contractQualifierRange = Advance().range;
    if (Check(TokenType::Own) || Check(TokenType::Lend)) {
        const Token contract = Advance();
        auto type = ParseType();
        if (!type) return nullptr;
        const bool ownedSlice = contract.type == TokenType::Own &&
                                type->TypeForm() == TypeKind::Slice;
        if ((!ownedSlice && type->TypeForm() != TypeKind::Pointer) ||
            (!ownedSlice &&
             (contract.type == TokenType::Own ? !allowOwn : !allowLend))) {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::UnexpectedToken, contract.range,
                "ownership contracts require an owning slice or a raw pointer "
                "parameter, owning return, or owning field; references never "
                "own or lend");
            return nullptr;
        }
        type->SetContract(contract.type == TokenType::Own
                              ? OwnershipContract::Own
                              : OwnershipContract::Lend);
        if (constContract) {
            if (type->IsConst()) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::UnexpectedToken,
                    type->QualifierRange(), "duplicate const qualifier");
                return nullptr;
            }
            type->SetConst(contractQualifierRange);
        }
        return type;
    }
    const source::SourceLocation start = Current().range.start;
    source::SourceRange qualifierRange;
    const bool explicitConst = Check(TokenType::Const);
    if (explicitConst) qualifierRange = Advance().range;
    const Token& token = Current();
    const bool alias =
        token.type == TokenType::ConstPtr || token.type == TokenType::ConstRef;
    if (explicitConst && alias) {
        _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                            token.range, "duplicate const qualifier");
        return nullptr;
    }
    if (token.type == TokenType::Mul || token.type == TokenType::Ampersand ||
        alias) {
        Advance();
        std::unique_ptr<TypeNode> target = ParseType();
        if (target == nullptr) return nullptr;
        const source::SourceRange range{start, target->Range().end};
        const TypeKind kind =
            token.type == TokenType::Mul || token.type == TokenType::ConstPtr
                ? TypeKind::Pointer
                : TypeKind::Reference;
        return std::make_unique<TypeNode>(range, kind, std::move(target),
                                          explicitConst || alias,
                                          alias ? token.range : qualifierRange);
    }
    if (Match(TokenType::LBracket)) {
        if (Match(TokenType::RBracket)) {
            auto target = ParseType();
            if (target == nullptr) return nullptr;
            const source::SourceRange range{start, target->Range().end};
            return std::make_unique<TypeNode>(range, TypeKind::Slice,
                                              std::move(target), explicitConst,
                                              qualifierRange);
        }
        const std::optional<ParsedArrayLength> length = ParseArrayLength();
        if (!length.has_value() ||
            Consume(TokenType::RBracket, "']' after array length") == nullptr)
            return nullptr;
        std::unique_ptr<TypeNode> target = ParseType();
        if (target == nullptr) return nullptr;
        const source::SourceRange range{start, target->Range().end};
        return std::make_unique<TypeNode>(range, TypeKind::Array,
                                          std::move(target), explicitConst,
                                          qualifierRange, length->value,
                                          length->name, length->range);
    }
    if (Match(TokenType::LParen)) {
        std::vector<std::unique_ptr<TypeNode>> elements;
        do {
            auto element = ParseType(allowTupleOwners, false, allowTupleOwners);
            if (element == nullptr) return nullptr;
            elements.push_back(std::move(element));
        } while (Match(TokenType::Comma) && !Check(TokenType::RParen));
        const Token* close = Consume(TokenType::RParen, "')' after tuple type");
        if (close == nullptr) return nullptr;
        if (elements.size() < 2) {
            ReportUnexpectedToken(
                "after tuple type: at least two elements are required");
            return nullptr;
        }
        return std::make_unique<TypeNode>(
            source::SourceRange{start, close->range.end}, std::move(elements),
            explicitConst, qualifierRange);
    }
    if (Match(TokenType::Identifier)) {
        std::string name = token.value;
        auto end = token.range.end;
        if (_importAliases.contains(name) && Match(TokenType::Scope)) {
            const Token* member = Consume(TokenType::Identifier,
                                          "type name after module qualifier");
            if (!member) return nullptr;
            name += "::" + member->value;
            end = member->range.end;
        }
        auto type =
            std::make_unique<TypeNode>(source::SourceRange{start, end}, name,
                                       explicitConst, qualifierRange);
        if (Check(TokenType::Less)) type->typeArguments = ParseTypeArguments();
        return type;
    }
    PrimitiveType type;

    switch (token.type) {
        case TokenType::Error:
            type = PrimitiveType::ErrorValue;
            break;
        case TokenType::I8:
            type = PrimitiveType::I8;
            break;
        case TokenType::I16:
            type = PrimitiveType::I16;
            break;
        case TokenType::I32:
            type = PrimitiveType::I32;
            break;
        case TokenType::I64:
            type = PrimitiveType::I64;
            break;
        case TokenType::ISize:
            type = PrimitiveType::ISize;
            break;
        case TokenType::U8:
            type = PrimitiveType::U8;
            break;
        case TokenType::U16:
            type = PrimitiveType::U16;
            break;
        case TokenType::U32:
            type = PrimitiveType::U32;
            break;
        case TokenType::U64:
            type = PrimitiveType::U64;
            break;
        case TokenType::USize:
            type = PrimitiveType::USize;
            break;
        case TokenType::F32:
            type = PrimitiveType::F32;
            break;
        case TokenType::F64:
            type = PrimitiveType::F64;
            break;
        case TokenType::Bool:
            type = PrimitiveType::Bool;
            break;
        case TokenType::Char:
            type = PrimitiveType::Char;
            break;
        case TokenType::Void:
            type = PrimitiveType::Void;
            break;
        case TokenType::String:
            type = PrimitiveType::String;
            break;
        case TokenType::StringView:
            type = PrimitiveType::StringView;
            break;
        default:
            _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                                token.range, "expected a type");
            return nullptr;
    }

    Advance();
    return std::make_unique<TypeNode>(
        source::SourceRange{start, token.range.end}, type, explicitConst,
        qualifierRange);
}

std::unique_ptr<Parameter> Parser::ParseParameter() {
    const source::SourceLocation start = Current().range.start;
    std::unique_ptr<TypeNode> type = ParseType(true, true);
    if (type == nullptr) {
        return nullptr;
    }

    const Token* name = Consume(TokenType::Identifier, "parameter name");
    if (name == nullptr) {
        return nullptr;
    }

    std::unique_ptr<Expression> defaultValue;
    source::SourceLocation end = name->range.end;
    if (Match(TokenType::Assign)) {
        defaultValue = ParseExpression();
        if (defaultValue == nullptr) return nullptr;
        end = defaultValue->Range().end;
    }

    return std::make_unique<Parameter>(source::SourceRange{start, end},
                                       std::move(type), name->value,
                                       name->range, std::move(defaultValue));
}

std::unique_ptr<Parameter> Parser::ParseCallableParameter() {
    const source::SourceLocation start = Current().range.start;
    std::unique_ptr<TypeNode> type = ParseType(true, true, true);
    if (type == nullptr) return nullptr;

    std::string name;
    source::SourceRange nameRange = type->Range();
    if (Check(TokenType::Identifier)) {
        const Token& token = Advance();
        name = token.value;
        nameRange = token.range;
    }
    return std::make_unique<Parameter>(
        source::SourceRange{start, nameRange.end}, std::move(type),
        std::move(name), nameRange);
}

std::unique_ptr<CallableTypeDeclaration>
Parser::ParseCallableTypeDeclaration() {
    const auto tokenStart = _position;
    const source::SourceLocation start = Current().range.start;
    bool isUnsafe = false;
    bool isOnce = false;
    while (Check(TokenType::Unsafe) || Check(TokenType::Once)) {
        const Token& modifier = Advance();
        bool& present = modifier.type == TokenType::Unsafe ? isUnsafe : isOnce;
        if (present)
            _diagnostics.Report(
                diagnostics::DiagnosticCode::UnexpectedToken, modifier.range,
                "duplicate callable modifier '" + modifier.value + "'");
        present = true;
    }
    if (Consume(TokenType::Func, "'func'") == nullptr) return nullptr;
    const Token* name = Consume(TokenType::Identifier, "callable type name");
    if (name == nullptr) return nullptr;
    const auto parameterStart = _position;
    std::map<std::string, std::string> genericConstraints;
    auto genericParameters = ParseGenericParameters(&genericConstraints);
    const auto parameterEnd = _position;
    const bool isCrashable = Match(TokenType::Bang);
    if (Consume(TokenType::LParen, "'(' after callable type name") == nullptr)
        return nullptr;

    std::vector<std::unique_ptr<Parameter>> parameters;
    while (!Check(TokenType::RParen) && !IsAtEnd()) {
        auto parameter = ParseCallableParameter();
        if (parameter == nullptr) return nullptr;
        parameters.push_back(std::move(parameter));
        if (!Match(TokenType::Comma)) break;
    }
    if (Consume(TokenType::RParen, "')' after callable parameters") == nullptr)
        return nullptr;
    if (Consume(TokenType::FatArrow, "'=>' after callable parameters") ==
        nullptr)
        return nullptr;
    if (Consume(TokenType::LParen, "'(' before callable results") == nullptr)
        return nullptr;

    std::vector<std::unique_ptr<TypeNode>> results;
    while (!Check(TokenType::RParen) && !IsAtEnd()) {
        auto result = ParseType(true, false, true);
        if (result == nullptr) return nullptr;
        results.push_back(std::move(result));
        if (!Match(TokenType::Comma)) break;
    }
    if (Consume(TokenType::RParen, "')' after callable results") == nullptr)
        return nullptr;

    std::vector<std::string> borrowSources;
    std::vector<source::SourceRange> borrowSourceRanges;
    if (!ParseBorrowSources(parameters, borrowSources, borrowSourceRanges))
        return nullptr;
    const Token* semicolon =
        Consume(TokenType::SemiColon, "';' after callable type declaration");
    if (semicolon == nullptr) return nullptr;
    auto declaration = std::make_unique<CallableTypeDeclaration>(
        source::SourceRange{start, semicolon->range.end}, name->value,
        name->range, std::move(parameters), std::move(results), isUnsafe,
        isOnce, isCrashable, std::move(borrowSources),
        std::move(borrowSourceRanges));
    declaration->genericParameters = std::move(genericParameters);
    declaration->genericConstraints = std::move(genericConstraints);
    if (parameterStart != parameterEnd)
        declaration->parameterTokenRanges.emplace_back(
            parameterStart - tokenStart, parameterEnd - tokenStart);
    declaration->nameTokenIndex =
        static_cast<std::size_t>(name - _tokens.data()) - tokenStart;
    declaration->templateTokens.assign(_tokens.begin() + tokenStart,
                                       _tokens.begin() + _position);
    return declaration;
}

bool Parser::ParseBorrowSources(
    const std::vector<std::unique_ptr<Parameter>>& parameters,
    std::vector<std::string>& sources, std::vector<source::SourceRange>& ranges,
    const std::string* variadicPackName, bool* borrowsVariadicPack) {
    if (!Match(TokenType::LeftArrow)) return true;

    const auto parseExpandedSource = [&]() {
        const Token* args =
            Consume(TokenType::Identifier, "'args' after '<- ...'");
        if (args == nullptr) return false;
        if (variadicPackName != nullptr && args->value == *variadicPackName) {
            if (borrowsVariadicPack != nullptr && *borrowsVariadicPack) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::InvalidBorrowContract,
                    args->range,
                    "duplicate borrow source '..." + args->value + "'");
                return false;
            }
            if (borrowsVariadicPack != nullptr) *borrowsVariadicPack = true;
            return true;
        }
        if (args->value != "args" || variadicPackName != nullptr) {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::InvalidBorrowContract, args->range,
                "expanded borrow source '..." + args->value +
                    "' must name the variadic pack");
            return false;
        }
        if (parameters.empty()) {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::InvalidBorrowContract, args->range,
                "'<- ...args' requires at least one named parameter");
            return false;
        }
        for (const auto& parameter : parameters) {
            if (parameter->Name().empty()) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::InvalidBorrowContract,
                    parameter->Range(),
                    "'<- ...args' requires every parameter to be named");
                return false;
            }
            sources.push_back(parameter->Name());
            ranges.push_back(parameter->NameRange());
        }
        return true;
    };

    if (Match(TokenType::Ellipsis)) {
        return parseExpandedSource();
    }

    if (Match(TokenType::LParen)) {
        if (Check(TokenType::RParen)) {
            const Token* close =
                Consume(TokenType::RParen, "borrow sources after '<- ('");
            _diagnostics.Report(
                diagnostics::DiagnosticCode::InvalidBorrowContract,
                close == nullptr ? Current().range : close->range,
                "a grouped borrow contract requires at least one source");
            return false;
        }
        while (!Check(TokenType::RParen) && !IsAtEnd()) {
            if (Match(TokenType::Ellipsis)) {
                if (!parseExpandedSource()) return false;
                if (!Match(TokenType::Comma)) break;
                continue;
            }
            const Token* source =
                Consume(TokenType::Identifier, "borrow source name");
            if (source == nullptr) return false;
            if (variadicPackName != nullptr &&
                source->value == *variadicPackName) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::InvalidBorrowContract,
                    source->range,
                    "variadic borrow source must be expanded as '..." +
                        source->value + "'");
                return false;
            }
            sources.push_back(source->value);
            ranges.push_back(source->range);
            if (!Match(TokenType::Comma)) break;
        }
        return Consume(TokenType::RParen, "')' after grouped borrow sources") !=
               nullptr;
    }

    const Token* source =
        Consume(TokenType::Identifier, "borrow source after '<-'");
    if (source == nullptr) return false;
    if (variadicPackName != nullptr && source->value == *variadicPackName) {
        _diagnostics.Report(diagnostics::DiagnosticCode::InvalidBorrowContract,
                            source->range,
                            "variadic borrow source must be expanded as '..." +
                                source->value + "'");
        return false;
    }
    sources.push_back(source->value);
    ranges.push_back(source->range);
    return true;
}

std::unique_ptr<FunctionDeclaration> Parser::ParseFunctionDeclaration(
    const std::string& implicitOwner, MethodCategory* interfaceCategory,
    source::SourceRange* categoryRange) {
    const auto tokenStart = _position;
    std::vector<std::pair<std::size_t, std::size_t>> erased;
    auto parametersAtName =
        [&](Parser& parser, std::map<std::string, std::string>& constraints) {
            const auto begin = _position;
            auto parameters = parser.ParseGenericParameters(&constraints);
            if (_position != begin)
                erased.emplace_back(begin - tokenStart, _position - tokenStart);
            return parameters;
        };
    const source::SourceLocation start = Current().range.start;
    std::vector<FunctionModifier> modifiers;
    while (Check(TokenType::Unsafe) || Check(TokenType::Private) ||
           Check(TokenType::Protected) || Check(TokenType::Extern) ||
           Check(TokenType::Inline) || Check(TokenType::NoInline) ||
           Check(TokenType::Async)) {
        const TokenType modifierToken = Advance().type;
        const auto modifier =
            modifierToken == TokenType::Async     ? FunctionModifier::Async
            : modifierToken == TokenType::Inline ? FunctionModifier::Inline
            : modifierToken == TokenType::NoInline
                ? FunctionModifier::NoInline
            : modifierToken == TokenType::Unsafe  ? FunctionModifier::Unsafe
            : modifierToken == TokenType::Private ? FunctionModifier::Private
            : modifierToken == TokenType::Protected
                ? FunctionModifier::Protected
                : FunctionModifier::Extern;
        if (std::find(modifiers.begin(), modifiers.end(), modifier) !=
            modifiers.end())
            ReportUnexpectedToken("after duplicate function modifier");
        modifiers.push_back(modifier);
    }
    std::unique_ptr<TypeNode> returnType = ParseType(true, false, true);
    if (returnType == nullptr) {
        return nullptr;
    }

    const Token* name = !implicitOwner.empty() && Check(TokenType::Shoot)
                            ? &Advance()
                            : Consume(TokenType::Identifier, "function name");
    if (name == nullptr) {
        return nullptr;
    }
    if (std::find(modifiers.begin(), modifiers.end(), FunctionModifier::Inline) !=
            modifiers.end() &&
        std::find(modifiers.begin(), modifiers.end(),
                  FunctionModifier::NoInline) != modifiers.end())
        _diagnostics.Report(
            diagnostics::DiagnosticCode::UnexpectedToken, name->range,
            "a function cannot be both inline and noinline");
    const auto ownerToken =
        static_cast<std::size_t>(name - _tokens.data()) - tokenStart;
    std::map<std::string, std::string> genericConstraints;
    auto genericParameters = parametersAtName(*this, genericConstraints);
    std::vector<std::string> ownerParameters;
    std::string owner = implicitOwner;
    if (Match(TokenType::Scope)) {
        ownerParameters = std::move(genericParameters);
        if (!genericConstraints.empty())
            _diagnostics.Report(
                diagnostics::DiagnosticCode::InvalidGeneric, name->range,
                "method owner parameters inherit constraints from their "
                "owning type");
        genericConstraints.clear();
        owner = name->value;
        name = Check(TokenType::Shoot)
                   ? &Advance()
                   : Consume(TokenType::Identifier, "method name after '::'");
        if (name == nullptr) return nullptr;
        genericParameters = parametersAtName(*this, genericConstraints);
    }
    const bool isCrashable = Match(TokenType::Bang);
    if (Consume(TokenType::LParen, "'(' after function name") == nullptr) {
        return nullptr;
    }

    std::vector<std::unique_ptr<Parameter>> parameters;
    std::string variadicPackName;
    source::SourceRange variadicPackRange;
    while (!Check(TokenType::RParen) && !IsAtEnd()) {
        if (Check(TokenType::Identifier) &&
            Peek(1).type == TokenType::Ellipsis) {
            const Token& pack = Advance();
            Advance();
            variadicPackName = pack.value;
            variadicPackRange = pack.range;
            if (Match(TokenType::Comma)) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::InvalidVariadic,
                    Current().range,
                    "a variadic pack must be the final parameter");
                while (!IsAtEnd() && !Check(TokenType::RParen)) Advance();
            }
            break;
        }
        std::unique_ptr<Parameter> parameter;
        // Receiver shorthand is only legal in the first slot of a method.
        if (!owner.empty() && parameters.empty() &&
            Check(TokenType::Identifier) && Current().value == "self") {
            const Token& self = Advance();
            auto receiver = std::make_unique<TypeNode>(self.range, owner);
            parameter = std::make_unique<Parameter>(
                receiver->Range(), std::move(receiver), self.value, self.range);
        } else if (!owner.empty() && parameters.empty() &&
                   (Check(TokenType::Ampersand) || Check(TokenType::Mul)) &&
                   ((Peek(1).type == TokenType::Identifier &&
                     Peek(1).value == "self") ||
                    (Peek(1).type == TokenType::Const &&
                     Peek(2).type == TokenType::Identifier &&
                     Peek(2).value == "self"))) {
            const Token& prefix = Advance();
            const bool readonly = Match(TokenType::Const);
            const Token& self = Advance();
            auto target =
                std::make_unique<TypeNode>(self.range, owner, readonly);
            auto receiver = std::make_unique<TypeNode>(
                source::SourceRange{prefix.range.start, self.range.end},
                prefix.type == TokenType::Mul ? TypeKind::Pointer
                                              : TypeKind::Reference,
                std::move(target));
            parameter = std::make_unique<Parameter>(
                receiver->Range(), std::move(receiver), self.value, self.range);
        } else
            parameter = ParseParameter();
        if (parameter != nullptr) {
            parameters.push_back(std::move(parameter));
        } else {
            while (!IsAtEnd() && !Check(TokenType::Comma) &&
                   !Check(TokenType::RParen)) {
                Advance();
            }
        }

        if (!Match(TokenType::Comma)) {
            break;
        }
    }

    if (Consume(TokenType::RParen, "')' after parameters") == nullptr) {
        return nullptr;
    }

    if (interfaceCategory != nullptr) {
        *interfaceCategory = MethodCategory::Missing;
        if (categoryRange != nullptr) *categoryRange = {};
        const Token* category = nullptr;
        if (Check(TokenType::Virtual) || Check(TokenType::Default) ||
            Check(TokenType::Final)) {
            category = &Advance();
            *interfaceCategory =
                category->type == TokenType::Virtual   ? MethodCategory::Virtual
                : category->type == TokenType::Default ? MethodCategory::Default
                                                       : MethodCategory::Final;
        } else {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::ExpectedToken, Current().range,
                "expected 'virtual', 'default', or 'final' after interface "
                "method parameters");
            if (!Check(TokenType::LeftArrow) && !Check(TokenType::SemiColon) &&
                !Check(TokenType::RCurly) && !Check(TokenType::LCurly) &&
                !IsAtEnd()) {
                category = &Advance();
                *interfaceCategory = MethodCategory::Invalid;
            }
        }
        if (category != nullptr && categoryRange != nullptr)
            *categoryRange = category->range;
    } else if (Match(TokenType::Override)) {
        modifiers.push_back(FunctionModifier::Override);
    }

    std::vector<std::string> borrowSources;
    std::vector<source::SourceRange> borrowSourceRanges;
    bool borrowsVariadicPack = false;
    const std::string* packName =
        variadicPackName.empty() ? nullptr : &variadicPackName;
    if (!ParseBorrowSources(parameters, borrowSources, borrowSourceRanges,
                            packName, &borrowsVariadicPack))
        return nullptr;

    if (interfaceCategory == nullptr && Match(TokenType::Override)) {
        if (std::find(modifiers.begin(), modifiers.end(),
                      FunctionModifier::Override) != modifiers.end())
            ReportUnexpectedToken("after duplicate override modifier");
        else
            modifiers.push_back(FunctionModifier::Override);
    }
    std::unique_ptr<BlockStatement> body;
    source::SourceLocation end;
    if (interfaceCategory != nullptr) {
        const Token* semicolon =
            Consume(TokenType::SemiColon, "';' after interface method");
        if (semicolon == nullptr) return nullptr;
        end = semicolon->range.end;
        body = std::make_unique<BlockStatement>(
            semicolon->range, std::vector<std::unique_ptr<Statement>>{});
    } else if (std::find(modifiers.begin(), modifiers.end(),
                         FunctionModifier::Extern) != modifiers.end()) {
        const Token* semicolon =
            Consume(TokenType::SemiColon, "';' after extern declaration");
        if (semicolon == nullptr) return nullptr;
        end = semicolon->range.end;
        body = std::make_unique<BlockStatement>(
            semicolon->range, std::vector<std::unique_ptr<Statement>>{});
    } else {
        body = ParseBlockStatement();
        if (body == nullptr) return nullptr;
        end = body->Range().end;
    }

    auto declaration = std::make_unique<FunctionDeclaration>(
        source::SourceRange{start, end}, std::move(modifiers),
        std::move(returnType), name->value, std::move(parameters),
        std::move(body), name->range, std::move(owner),
        std::move(borrowSources), std::move(borrowSourceRanges),
        std::move(variadicPackName), variadicPackRange, borrowsVariadicPack,
        isCrashable);
    declaration->genericParameters = std::move(genericParameters);
    declaration->ownerParameters = std::move(ownerParameters);
    declaration->genericConstraints = std::move(genericConstraints);
    declaration->parameterTokenRanges = std::move(erased);
    declaration->nameTokenIndex =
        static_cast<std::size_t>(name - _tokens.data()) - tokenStart;
    declaration->ownerTokenIndex = ownerToken;
    declaration->templateTokens.assign(_tokens.begin() + tokenStart,
                                       _tokens.begin() + _position);
    return declaration;
}

std::unique_ptr<ErrorDeclaration> Parser::ParseErrorDeclaration() {
    const auto start = Advance().range.start;
    const Token* name = Consume(TokenType::Identifier, "error type name");
    if (name == nullptr ||
        Consume(TokenType::LCurly, "'{' after error type name") == nullptr)
        return nullptr;
    std::vector<ErrorVariant> variants;
    if (!Check(TokenType::RCurly)) {
        do {
            const Token* variant =
                Consume(TokenType::Identifier, "error variant name");
            if (variant == nullptr) return nullptr;
            variants.push_back({variant->value, variant->range});
        } while (Match(TokenType::Comma) && !Check(TokenType::RCurly));
    }
    const Token* close = Consume(TokenType::RCurly, "'}' after error variants");
    if (close == nullptr) return nullptr;
    return std::make_unique<ErrorDeclaration>(
        source::SourceRange{start, close->range.end}, name->value, name->range,
        std::move(variants));
}

std::unique_ptr<InterfaceMethod> Parser::ParseInterfaceMethod(
    const std::string& owner) {
    MethodCategory category = MethodCategory::Missing;
    source::SourceRange categoryRange;
    auto signature = ParseFunctionDeclaration(owner, &category, &categoryRange);
    if (signature == nullptr) return nullptr;
    const source::SourceRange range = signature->Range();
    return std::make_unique<InterfaceMethod>(range, std::move(signature),
                                             category, categoryRange);
}

std::unique_ptr<InterfaceDeclaration> Parser::ParseInterfaceDeclaration() {
    const auto tokenStart = _position;
    const source::SourceLocation start = Advance().range.start;
    const Token* name = Consume(TokenType::Identifier, "interface name");
    if (name == nullptr) return nullptr;

    auto parents = ParseNominalParents("interface");
    if (Consume(TokenType::LCurly, "'{' after interface header") == nullptr)
        return nullptr;

    std::vector<std::unique_ptr<InterfaceMethod>> methods;
    while (!Check(TokenType::RCurly) && !IsAtEnd()) {
        const std::size_t methodStart = _position;
        auto method = ParseInterfaceMethod(name->value);
        if (method != nullptr) {
            methods.push_back(std::move(method));
            continue;
        }

        while (!IsAtEnd() && !Check(TokenType::SemiColon) &&
               !Check(TokenType::RCurly))
            Advance();
        Match(TokenType::SemiColon);
        if (_position == methodStart && !IsAtEnd() && !Check(TokenType::RCurly))
            Advance();
    }

    const Token* close = Consume(TokenType::RCurly, "'}' after interface body");
    const Token* end =
        close == nullptr
            ? nullptr
            : Consume(TokenType::SemiColon, "';' after interface declaration");
    if (close == nullptr || end == nullptr) return nullptr;

    auto declaration = std::make_unique<InterfaceDeclaration>(
        source::SourceRange{start, end->range.end}, name->value, name->range,
        std::move(parents), std::move(methods));
    declaration->nameTokenIndex =
        static_cast<std::size_t>(name - _tokens.data()) - tokenStart;
    declaration->templateTokens.assign(_tokens.begin() + tokenStart,
                                       _tokens.begin() + _position);
    return declaration;
}

std::unique_ptr<EnumDeclaration> Parser::ParseEnumDeclaration() {
    const source::SourceLocation start = Advance().range.start;
    const Token* name = Consume(TokenType::Identifier, "enum type name");
    if (name == nullptr) return nullptr;

    std::unique_ptr<TypeNode> backingType;
    if (Match(TokenType::Colon)) {
        backingType = ParseType();
        if (backingType == nullptr) return nullptr;
    }
    auto conformances = ParseNominalParents("enum");
    if (Consume(TokenType::LCurly, "'{' after enum type name") == nullptr)
        return nullptr;

    std::vector<EnumVariant> variants;
    while (!Check(TokenType::RCurly) && !IsAtEnd()) {
        bool isDefault = false;
        if (Check(TokenType::Default) &&
            Peek(1).type == TokenType::Identifier) {
            Advance();
            isDefault = true;
        }
        const Token* variant =
            Consume(TokenType::Identifier, "enum variant name");
        if (variant == nullptr) return nullptr;

        std::string discriminant;
        source::SourceRange discriminantRange;
        if (Match(TokenType::Assign)) {
            const Token* minus = nullptr;
            if (Check(TokenType::Sub)) minus = &Advance();
            const Token* value =
                Consume(TokenType::NumberLiteral, "integer discriminant");
            if (value == nullptr) return nullptr;
            discriminant = minus ? "-" + value->value : value->value;
            discriminantRange = minus ? source::SourceRange{minus->range.start,
                                                            value->range.end}
                                      : value->range;
        }
        variants.push_back({variant->value, variant->range, isDefault,
                            std::move(discriminant), discriminantRange});
        if (!Match(TokenType::Comma)) break;
    }
    const Token* close = Consume(TokenType::RCurly, "'}' after enum variants");
    if (close == nullptr) return nullptr;
    return std::make_unique<EnumDeclaration>(
        source::SourceRange{start, close->range.end}, name->value, name->range,
        std::move(backingType), std::move(variants), std::move(conformances));
}

std::unique_ptr<StructureDeclaration> Parser::ParseStructureDeclaration() {
    const auto tokenStart = _position;
    const auto start = Advance().range.start;
    const Token* name = Consume(TokenType::Identifier, "structure name");
    const auto parameterStart = _position;
    std::map<std::string, std::string> genericConstraints;
    auto genericParameters = ParseGenericParameters(&genericConstraints);
    const auto parameterEnd = _position;
    auto conformances = ParseNominalParents("structure");
    if (!name || !Consume(TokenType::LCurly, "'{' after structure name"))
        return nullptr;
    std::vector<std::unique_ptr<StructureField>> fields;
    bool privateBlock = false;
    while (!IsAtEnd()) {
        if (Match(TokenType::RCurly)) {
            if (privateBlock) {
                privateBlock = false;
                continue;
            }
            const Token* end = Consume(TokenType::SemiColon,
                                       "';' after structure declaration");
            if (!end) return nullptr;
            auto declaration = std::make_unique<StructureDeclaration>(
                source::SourceRange{start, end->range.end}, name->value,
                name->range, std::move(fields), std::move(conformances));
            declaration->genericParameters = std::move(genericParameters);
            declaration->genericConstraints = std::move(genericConstraints);
            if (parameterStart != parameterEnd)
                declaration->parameterTokenRanges.emplace_back(
                    parameterStart - tokenStart, parameterEnd - tokenStart);
            declaration->nameTokenIndex =
                static_cast<std::size_t>(name - _tokens.data()) - tokenStart;
            declaration->templateTokens.assign(_tokens.begin() + tokenStart,
                                               _tokens.begin() + _position);
            return declaration;
        }
        std::vector<DecorationApplication> decorations = ParseDecorations();
        bool isPrivate = privateBlock;
        if (Match(TokenType::Private)) {
            isPrivate = true;
            if (Match(TokenType::LCurly)) {
                if (!decorations.empty())
                    _diagnostics.Report(
                        diagnostics::DiagnosticCode::UnexpectedToken,
                        decorations.front().range,
                        "decorations cannot target a private field group");
                if (privateBlock) {
                    ReportUnexpectedToken("in nested private block");
                    return nullptr;
                }
                privateBlock = true;
                continue;
            }
        }
        auto type = ParseType(true);
        if (!type) return nullptr;
        const auto fieldStart = type->Range().start;
        struct ParsedField {
            std::string name;
            source::SourceRange nameRange;
            std::unique_ptr<Expression> initializer;
        };
        std::vector<ParsedField> parsedFields;
        do {
            const Token* field = Consume(TokenType::Identifier, "field name");
            if (!field) return nullptr;
            std::unique_ptr<Expression> initializer;
            if (Match(TokenType::Assign)) {
                initializer = ParseExpression();
                if (!initializer) return nullptr;
            }
            parsedFields.push_back(
                {field->value, field->range, std::move(initializer)});
        } while (Match(TokenType::Comma));
        const Token* end =
            Consume(TokenType::SemiColon, "';' after structure field");
        if (!end) return nullptr;
        for (std::size_t index = 0; index < parsedFields.size(); ++index) {
            ParsedField& field = parsedFields[index];
            fields.push_back(std::make_unique<StructureField>(
                source::SourceRange{
                    index == 0 ? fieldStart : field.nameRange.start,
                    end->range.end},
                CloneType(*type), std::move(field.name), field.nameRange,
                std::move(field.initializer), isPrivate, decorations));
        }
    }
    ReportUnexpectedToken("in structure declaration");
    return nullptr;
}

std::vector<DecorationApplication> Parser::ParseDecorations() {
    std::vector<DecorationApplication> decorations;
    while (Check(TokenType::At)) {
        const source::SourceLocation start = Advance().range.start;
        DecorationApplication decoration;
        const Token* segment =
            Consume(TokenType::Identifier, "decoration name after '@'");
        if (!segment) break;
        decoration.path.push_back(segment->value);
        decoration.pathRanges.push_back(segment->range);
        source::SourceLocation end = segment->range.end;
        while (Match(TokenType::Scope)) {
            segment =
                Consume(TokenType::Identifier, "decoration name after '::'");
            if (!segment) break;
            decoration.path.push_back(segment->value);
            decoration.pathRanges.push_back(segment->range);
            end = segment->range.end;
        }
        if (Match(TokenType::LParen)) {
            if (!Check(TokenType::RParen)) {
                do {
                    const Token& token = Current();
                    DecorationArgument argument{
                        DecorationArgumentKind::Expression,
                        token.value,
                        token.range,
                        {}};
                    if (Check(TokenType::Structure) || Check(TokenType::Enum) ||
                        Check(TokenType::Interface) ||
                        Check(TokenType::Default)) {
                        argument.kind = DecorationArgumentKind::Identifier;
                        Advance();
                    } else {
                        auto expression = ParseExpression();
                        if (!expression) break;
                        argument.range = expression->Range();
                        if (expression->Kind() == AstNodeKind::NameExpression)
                            argument.kind = DecorationArgumentKind::Identifier;
                        else if (expression->Kind() ==
                                     AstNodeKind::LiteralExpression &&
                                 token.type == TokenType::StringLiteral)
                            argument.kind = DecorationArgumentKind::String;
                        argument.expression = std::move(expression);
                    }
                    decoration.arguments.push_back(std::move(argument));
                } while (Match(TokenType::Comma));
            }
            if (const Token* close = Consume(TokenType::RParen,
                                             "')' after decoration arguments"))
                end = close->range.end;
        }
        decoration.range = {start, end};
        decorations.push_back(std::move(decoration));
    }
    return decorations;
}

std::unique_ptr<BehaviorDeclaration> Parser::ParseBehaviorDeclaration() {
    const Token keyword = Advance();
    DecorationApplication decoration;
    const Token* name =
        Consume(TokenType::Identifier, "owning decoration name");
    if (!name) return nullptr;
    decoration.path.push_back(name->value);
    decoration.pathRanges.push_back(name->range);
    while (Match(TokenType::Scope)) {
        name = Consume(TokenType::Identifier, "decoration name after '::'");
        if (!name) return nullptr;
        decoration.path.push_back(name->value);
        decoration.pathRanges.push_back(name->range);
    }
    decoration.range = {decoration.pathRanges.front().start, name->range.end};
    std::string parameter;
    source::SourceRange parameterRange = Current().range;
    bool validParameter = false;
    if (Match(TokenType::Less)) {
        if (Check(TokenType::Identifier)) {
            const Token& binder = Advance();
            parameter = binder.value;
            parameterRange = binder.range;
            validParameter = Check(TokenType::Greater);
        }
        if (!validParameter) {
            while (!IsAtEnd() && !Check(TokenType::Greater) &&
                   !Check(TokenType::FatArrow) && !Check(TokenType::LCurly))
                Advance();
        }
        Match(TokenType::Greater);
    }
    if (!validParameter)
        _diagnostics.Report(
            diagnostics::DiagnosticCode::InvalidBehaviorParameter,
            parameterRange,
            "a behavior requires exactly one unconstrained "
            "target parameter; type arguments, constraints, "
            "defaults and additional parameters are forbidden");
    if (!Consume(TokenType::FatArrow, "'=>' after behavior target parameter"))
        return nullptr;
    const Token target = Advance();
    const DecorationTarget targetKind =
        target.type == TokenType::Structure ? DecorationTarget::Structure
        : target.type == TokenType::Enum    ? DecorationTarget::Enum
                                            : DecorationTarget::Invalid;
    if (targetKind == DecorationTarget::Invalid)
        _diagnostics.Report(diagnostics::DiagnosticCode::InvalidBehavior,
                            target.range,
                            "behavior target must be structure or enum");
    if (!Check(TokenType::ShiftLeft))
        _diagnostics.Report(diagnostics::DiagnosticCode::InvalidBehavior,
                            Current().range,
                            "behavior requires interface roots after '<<'");
    auto roots = ParseNominalParents("behavior");
    if (!Consume(TokenType::LCurly, "'{' after behavior header"))
        return nullptr;
    std::vector<std::unique_ptr<FunctionDeclaration>> methods;
    while (!Check(TokenType::RCurly) && !IsAtEnd()) {
        const std::size_t before = _position;
        _inBehaviorMethod = true;
        auto method = ParseFunctionDeclaration(parameter);
        _inBehaviorMethod = false;
        if (method)
            methods.push_back(std::move(method));
        else {
            while (!IsAtEnd() && !Check(TokenType::RCurly) &&
                   !Check(TokenType::SemiColon))
                Advance();
            Match(TokenType::SemiColon);
        }
        if (_position == before && !IsAtEnd()) Advance();
    }
    const Token* close = Consume(TokenType::RCurly, "'}' after behavior body");
    if (!close) return nullptr;
    const Token* end =
        Consume(TokenType::SemiColon, "';' after behavior declaration");
    auto result = std::make_unique<BehaviorDeclaration>(source::SourceRange{
        keyword.range.start, end ? end->range.end : close->range.end});
    result->keywordRange = keyword.range;
    result->decoration = std::move(decoration);
    result->targetParameter = std::move(parameter);
    result->parameterRange = parameterRange;
    result->validParameter = validParameter;
    result->target = targetKind;
    result->targetRange = target.range;
    result->roots = std::move(roots);
    result->methods = std::move(methods);
    return result;
}

std::unique_ptr<DecorationDeclaration> Parser::ParseDecorationDeclaration() {
    const source::SourceLocation start = Advance().range.start;
    const Token* name = Consume(TokenType::Identifier, "decoration name");
    if (!name) return nullptr;
    const bool hasBody = Match(TokenType::LCurly);
    std::vector<DecorationSignature> signatures;
    if (hasBody) {
        while (!Check(TokenType::RCurly) && !IsAtEnd()) {
            // Retain the declaration and later top-level declarations during
            // incomplete edits. Recover each malformed signature locally.
            if (StartsTopLevelOnlyDeclaration()) break;
            const std::size_t before = _position;
            const auto parseSignature = [&]() -> bool {
                DecorationSignature signature;
                signature.range.start = Current().range.start;
                if (!Check(TokenType::Identifier) ||
                    Current().value != "application") {
                    ReportUnexpectedToken(
                        "expected 'application' in decoration body");
                    return false;
                }
                signature.applicationRange = Advance().range;
                if (!Consume(TokenType::LParen, "'(' after application"))
                    return false;
                while (!Check(TokenType::RParen) && !IsAtEnd()) {
                    if ((Check(TokenType::Structure) ||
                         Check(TokenType::Enum) ||
                         Check(TokenType::Interface)) &&
                        Peek(1).type == TokenType::Identifier) {
                        ReportUnexpectedToken(
                            "in incomplete application parameters");
                        return false;
                    }
                    DecorationParameter parameter;
                    parameter.range.start = Current().range.start;
                    if (Check(TokenType::Structure) || Check(TokenType::Enum) ||
                        Check(TokenType::Interface) ||
                        (Check(TokenType::Identifier) &&
                         (Peek(1).type == TokenType::Comma ||
                          Peek(1).type == TokenType::RParen))) {
                        const Token& marker = Advance();
                        parameter.marker = marker.value;
                        parameter.nameRange = marker.range;
                        parameter.range.end = marker.range.end;
                    } else {
                        parameter.type = ParseType();
                        if (!parameter.type) return false;
                        const Token* parameterName = Consume(
                            TokenType::Identifier, "decoration parameter name");
                        if (!parameterName) return false;
                        parameter.name = parameterName->value;
                        parameter.nameRange = parameterName->range;
                        parameter.range.end = parameterName->range.end;
                    }
                    signature.parameters.push_back(std::move(parameter));
                    if (!Match(TokenType::Comma)) break;
                }
                if (!Consume(TokenType::RParen,
                             "')' after application parameters"))
                    return false;
                if (!Check(TokenType::Identifier) ||
                    Current().value != "target") {
                    ReportUnexpectedToken(
                        "expected 'target' after application parameters");
                    return false;
                }
                signature.targetKeywordRange = Advance().range;
                signature.targetRange.start = Current().range.start;
                do {
                    if ((Check(TokenType::Structure) ||
                         Check(TokenType::Enum) ||
                         Check(TokenType::Interface)) &&
                        Peek(1).type == TokenType::Identifier) {
                        ReportUnexpectedToken(
                            "in incomplete decoration target");
                        return false;
                    }
                    if (!(Check(TokenType::Identifier) ||
                          Check(TokenType::Structure) ||
                          Check(TokenType::Enum) ||
                          Check(TokenType::Interface))) {
                        _diagnostics.Report(
                            diagnostics::DiagnosticCode::
                                InvalidDecorationTarget,
                            Current().range,
                            "malformed decoration target qualification");
                        return false;
                    }
                    const Token& part = Advance();
                    signature.targetPath.push_back(part.value);
                    signature.targetPathRanges.push_back(part.range);
                    signature.targetRange.end = part.range.end;
                } while (Match(TokenType::Scope));
                const auto& path = signature.targetPath;
                if (path == std::vector<std::string>{"structure"})
                    signature.target = DecorationTarget::Structure;
                else if (path == std::vector<std::string>{"structure", "field"})
                    signature.target = DecorationTarget::StructureField;
                else if (path == std::vector<std::string>{"enum"})
                    signature.target = DecorationTarget::Enum;
                else if (path == std::vector<std::string>{"interface"})
                    signature.target = DecorationTarget::Interface;
                else
                    _diagnostics.Report(
                        diagnostics::DiagnosticCode::InvalidDecorationTarget,
                        signature.targetRange,
                        path.size() > 1
                            ? "malformed decoration target qualification"
                            : "unsupported decoration target category");
                const Token* end = Consume(TokenType::SemiColon,
                                           "';' after application signature");
                signature.range.end =
                    end ? end->range.end : signature.targetRange.end;
                signatures.push_back(std::move(signature));
                return end != nullptr;
            };
            if (!parseSignature()) {
                while (!IsAtEnd() && !Check(TokenType::RCurly) &&
                       !Check(TokenType::SemiColon) &&
                       !StartsTopLevelOnlyDeclaration() &&
                       !(Check(TokenType::Identifier) &&
                         Current().value == "application" &&
                         _position != before))
                    Advance();
                Match(TokenType::SemiColon);
                if (_position == before && !IsAtEnd() &&
                    !Check(TokenType::RCurly))
                    Advance();
            }
        }
        Consume(TokenType::RCurly, "'}' after decoration body");
    }
    const Token* end =
        Consume(TokenType::SemiColon, "';' after decoration declaration");
    return std::make_unique<DecorationDeclaration>(
        source::SourceRange{start,
                            end ? end->range.end : Current().range.start},
        name->value, name->range, hasBody, std::move(signatures));
}

std::unique_ptr<TypeSetDeclaration> Parser::ParseTypeSetDeclaration() {
    const auto start = Advance().range.start;
    const Token* name = Consume(TokenType::Identifier, "type-set name");
    if (!name || !Consume(TokenType::LCurly, "'{' after type-set name"))
        return nullptr;

    std::vector<std::unique_ptr<TypeNode>> members;
    while (!Check(TokenType::RCurly) && !IsAtEnd()) {
        auto member = ParseType();
        if (!member) return nullptr;
        members.push_back(std::move(member));
        if (!Match(TokenType::Comma)) break;
    }
    const Token* close =
        Consume(TokenType::RCurly, "'}' after type-set members");
    const Token* end =
        close ? Consume(TokenType::SemiColon, "';' after type-set declaration")
              : nullptr;
    if (!close || !end) return nullptr;
    return std::make_unique<TypeSetDeclaration>(
        source::SourceRange{start, end->range.end}, name->value, name->range,
        std::move(members));
}

std::unique_ptr<ModuleConstantDeclaration>
Parser::ParseModuleConstantDeclaration() {
    const source::SourceLocation start = Current().range.start;
    auto type = ParseType();
    if (!type) return nullptr;
    const Token* name = Consume(TokenType::Identifier, "constant name");
    if (!name || !Consume(TokenType::Assign, "'=' after module constant name"))
        return nullptr;
    auto initializer = ParseExpression();
    if (!initializer) return nullptr;
    const Token* end =
        Consume(TokenType::SemiColon, "';' after module constant declaration");
    if (!end) return nullptr;
    return std::make_unique<ModuleConstantDeclaration>(
        source::SourceRange{start, end->range.end}, std::move(type),
        name->value, name->range, std::move(initializer));
}

std::unique_ptr<Declaration> Parser::ParseDeclaration() {
    if (Check(TokenType::At)) {
        std::vector<DecorationApplication> decorations = ParseDecorations();
        auto declaration = ParseDeclaration();
        if (declaration) declaration->decorations = std::move(decorations);
        return declaration;
    }
    if (Check(TokenType::Export) || Check(TokenType::Quiver)) {
        const Token modifier = Advance();
        auto declaration = ParseDeclaration();
        if (declaration) {
            if (declaration->exported || declaration->quiverVisible) {
                const std::string visibility =
                    modifier.type == TokenType::Export ? "export" : "quiver";
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::UnexpectedToken,
                    declaration->Range(),
                    "duplicate or conflicting visibility modifier '" +
                        visibility + "'");
            } else if (modifier.type == TokenType::Export) {
                declaration->exported = true;
            } else {
                declaration->quiverVisible = true;
            }
        }
        return declaration;
    }
    if (Check(TokenType::Test)) return ParseTestDeclaration();
    if (IsModuleConstantDeclaration()) return ParseModuleConstantDeclaration();
    if (Check(TokenType::TypeSet)) return ParseTypeSetDeclaration();
    if (Check(TokenType::Decoration)) return ParseDecorationDeclaration();
    if (Check(TokenType::Behavior)) return ParseBehaviorDeclaration();
    if (Check(TokenType::Structure)) return ParseStructureDeclaration();
    if (Check(TokenType::Interface)) return ParseInterfaceDeclaration();
    if (Check(TokenType::Enum)) return ParseEnumDeclaration();
    if (Check(TokenType::Error) && Peek(1).type == TokenType::Identifier &&
        Peek(2).type == TokenType::LCurly)
        return ParseErrorDeclaration();
    const bool callableType =
        Check(TokenType::Func) ||
        ((Check(TokenType::Unsafe) || Check(TokenType::Once)) &&
         (Peek(1).type == TokenType::Func ||
          ((Peek(1).type == TokenType::Unsafe ||
            Peek(1).type == TokenType::Once) &&
           Peek(2).type == TokenType::Func)));
    if (callableType) return ParseCallableTypeDeclaration();
    if (StartsType() || Check(TokenType::Unsafe) || Check(TokenType::Private) ||
        Check(TokenType::Protected) || Check(TokenType::Extern) ||
        Check(TokenType::Inline) || Check(TokenType::NoInline) ||
        Check(TokenType::Async)) {
        return ParseFunctionDeclaration();
    }

    ReportUnexpectedToken("at top level");
    return nullptr;
}

std::unique_ptr<FunctionDeclaration> Parser::ParseTestDeclaration() {
    const Token& keyword = Advance();
    const Token* name = Consume(TokenType::Identifier, "test name");
    if (name == nullptr ||
        Consume(TokenType::LParen, "'(' after test name") == nullptr)
        return nullptr;

    std::vector<std::unique_ptr<Parameter>> parameters;
    while (!Check(TokenType::RParen) && !IsAtEnd()) {
        auto parameter = ParseParameter();
        if (parameter != nullptr) parameters.push_back(std::move(parameter));
        if (!Match(TokenType::Comma)) break;
    }
    if (Consume(TokenType::RParen, "')' after test parameters") == nullptr)
        return nullptr;
    auto body = ParseBlockStatement();
    if (body == nullptr) return nullptr;

    auto declaration = std::make_unique<FunctionDeclaration>(
        source::SourceRange{keyword.range.start, body->Range().end},
        std::vector<FunctionModifier>{},
        std::make_unique<TypeNode>(keyword.range, PrimitiveType::Void),
        name->value, std::move(parameters), std::move(body), name->range);
    declaration->MarkTest();
    return declaration;
}

std::unique_ptr<BlockStatement> Parser::ParseBlockStatement(bool isUnsafe) {
    const source::SourceLocation start = Current().range.start;
    if (isUnsafe) Advance();
    const Token* openBrace = Consume(TokenType::LCurly, "'{' to start block");
    if (openBrace == nullptr) {
        return nullptr;
    }

    std::vector<std::unique_ptr<Statement>> statements;
    bool recoveredAtDeclaration = false;
    while (!Check(TokenType::RCurly) && !IsAtEnd()) {
        if (StartsTopLevelOnlyDeclaration()) {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::ExpectedToken, Current().range,
                "expected '}' to close block before top-level declaration");
            recoveredAtDeclaration = true;
            break;
        }
        if ((StartsType() || IsInferredVariableDeclaration()) &&
            !IsDestructureStatement()) {
            auto declarations = ParseVariableDeclarationStatements();
            if (declarations.empty()) {
                SynchronizeStatement();
                continue;
            }
            for (auto& declaration : declarations)
                statements.push_back(std::move(declaration));
            continue;
        }
        std::unique_ptr<Statement> statement = ParseStatement();
        if (statement != nullptr) {
            statements.push_back(std::move(statement));
        } else {
            SynchronizeStatement();
        }
    }

    const Token* closeBrace =
        recoveredAtDeclaration ? nullptr
                               : Consume(TokenType::RCurly, "'}' after block");
    const source::SourceLocation end =
        recoveredAtDeclaration
            ? Current().range.start
            : (closeBrace == nullptr ? Current().range.end
                                     : closeBrace->range.end);
    return std::make_unique<BlockStatement>(source::SourceRange{start, end},
                                            std::move(statements), isUnsafe);
}

std::unique_ptr<Statement> Parser::ParseStatement() {
    if (Check(TokenType::LCurly)) return ParseBlockStatement();
    if (Check(TokenType::Unsafe)) return ParseBlockStatement(true);
    if (Check(TokenType::Defer)) {
        const Token& keyword = Advance();
        auto call = ParseExpression();
        if (call == nullptr) return nullptr;
        const Token* end =
            Consume(TokenType::SemiColon, "';' after deferred call");
        const source::SourceRange range{
            keyword.range.start,
            end == nullptr ? call->Range().end : end->range.end};
        return std::make_unique<DeferStatement>(range, std::move(call));
    }
    if (Check(TokenType::Return)) {
        return ParseReturnStatement();
    }
    if (Check(TokenType::If)) {
        return ParseIfStatement();
    }
    if (Check(TokenType::While)) {
        return ParseWhileStatement();
    }
    if (Check(TokenType::Loop)) return ParseLoopStatement();
    if (Check(TokenType::For) && Peek(1).type == TokenType::Less)
        return ParseFieldIterationStatement();
    if (Check(TokenType::For)) return ParseRangeStatement();
    if (Check(TokenType::Proceed)) return ParseProceedStatement();
    if (Check(TokenType::Break)) return ParseBreakStatement();
    if (Check(TokenType::JumpTo)) return ParseJumpToStatement();
    if (Check(TokenType::Hash)) return ParsePositionStatement();
    if (IsDestructureStatement()) return ParseDestructureStatement();
    const source::SourceLocation start = Current().range.start;
    std::unique_ptr<Expression> expression = ParseExpression();
    if (expression == nullptr) {
        return nullptr;
    }
    const Token* semicolon =
        Consume(TokenType::SemiColon, "';' after expression");
    const source::SourceLocation end =
        semicolon == nullptr ? expression->Range().end : semicolon->range.end;
    return std::make_unique<ExpressionStatement>(
        source::SourceRange{start, end}, std::move(expression));
}

std::unique_ptr<Statement> Parser::ParseFieldIterationStatement() {
    const Token keyword = Advance();
    if (!_inBehaviorMethod)
        _diagnostics.Report(
            diagnostics::DiagnosticCode::InvalidReflectionContext,
            keyword.range,
            "field iteration requires a structure behavior method");
    Advance();  // '<'
    const auto fail = [&]() -> std::unique_ptr<Statement> {
        _diagnostics.Report(
            diagnostics::DiagnosticCode::InvalidFieldIteration, Current().range,
            "expected for<F> Field<T, F> field = T::fields() { ... }");
        // Stop at a block boundary or a new declaration during editor recovery.
        while (!IsAtEnd() && !Check(TokenType::LCurly) &&
               !Check(TokenType::RCurly) && !Check(TokenType::SemiColon) &&
               !StartsTopLevelOnlyDeclaration())
            Advance();
        if (Check(TokenType::LCurly)) return ParseBlockStatement();
        Match(TokenType::SemiColon);
        return nullptr;
    };
    if (!Check(TokenType::Identifier)) return fail();
    const Token binder = Advance();
    if (!Match(TokenType::Greater)) return fail();
    if (!Check(TokenType::Identifier) || Current().value != "Field")
        return fail();
    const Token field = Advance();
    if (!Match(TokenType::Less) || !Check(TokenType::Identifier)) return fail();
    const Token target = Advance();
    if (!Match(TokenType::Comma) || !Check(TokenType::Identifier))
        return fail();
    const Token valueType = Advance();
    if (!Match(TokenType::Greater) || !Check(TokenType::Identifier))
        return fail();
    const Token descriptor = Advance();
    if (!Match(TokenType::Assign)) return fail();
    auto pack = ParseExpression();
    if (!pack || !Check(TokenType::LCurly)) return fail();
    auto body = ParseBlockStatement();
    if (!body) return nullptr;
    auto result = std::make_unique<FieldIterationStatement>(
        source::SourceRange{keyword.range.start, body->Range().end});
    result->keywordRange = keyword.range;
    result->binderRange = binder.range;
    result->fieldRange = field.range;
    result->targetRange = target.range;
    result->valueTypeRange = valueType.range;
    result->descriptorRange = descriptor.range;
    result->packRange = pack->Range();
    result->binder = binder.value;
    result->target = target.value;
    result->valueType = valueType.value;
    result->descriptor = descriptor.value;
    result->pack = std::move(pack);
    result->body = std::move(body);
    return result;
}

bool Parser::HasParenthesizedBindings() const {
    if (!Check(TokenType::LParen)) return false;
    std::size_t depth = 0;
    bool comma = false;
    for (std::size_t offset = 0;; ++offset) {
        const TokenType token = Peek(offset).type;
        if (token == TokenType::EOF_TOKEN || token == TokenType::SemiColon ||
            token == TokenType::LCurly)
            return false;
        if (token == TokenType::Comma && depth == 1) comma = true;
        if (token == TokenType::LParen) ++depth;
        if (token == TokenType::RParen && --depth == 0)
            return comma && (Peek(offset + 1).type == TokenType::Assign ||
                             Peek(offset + 1).type == TokenType::DeclareAssign);
    }
}

bool Parser::IsDestructureStatement() const {
    if (HasParenthesizedBindings()) return true;
    std::size_t parentheses = 0;
    std::size_t brackets = 0;
    bool comma = false;
    for (std::size_t offset = 0;; ++offset) {
        const TokenType token = Peek(offset).type;
        if (token == TokenType::EOF_TOKEN || token == TokenType::SemiColon ||
            token == TokenType::LCurly || token == TokenType::RCurly)
            return false;
        if (parentheses == 0 && brackets == 0) {
            if (token == TokenType::Assign || token == TokenType::DeclareAssign)
                return comma;
            if (token == TokenType::Comma) comma = true;
        }
        if (token == TokenType::LParen) ++parentheses;
        if (token == TokenType::RParen) {
            if (parentheses == 0) return false;
            --parentheses;
        }
        if (token == TokenType::LBracket) ++brackets;
        if (token == TokenType::RBracket) {
            if (brackets == 0) return false;
            --brackets;
        }
    }
}

std::unique_ptr<Statement> Parser::ParseDestructureStatement() {
    const source::SourceLocation start = Current().range.start;
    const bool parenthesized = HasParenthesizedBindings();
    if (parenthesized) Advance();
    std::vector<std::unique_ptr<DestructureBinding>> bindings;
    std::unique_ptr<TypeNode> sharedType;
    do {
        std::unique_ptr<TypeNode> type;
        if (StartsType()) {
            type = ParseType();
            if (type == nullptr) return nullptr;
            if (!parenthesized) sharedType = CloneType(*type);
        } else if (!parenthesized && sharedType != nullptr) {
            type = CloneType(*sharedType);
        }
        const Token* name =
            Consume(TokenType::Identifier, "destructuring binding name or '_'");
        if (name == nullptr) return nullptr;
        bindings.push_back(std::make_unique<DestructureBinding>(
            name->range, name->value, std::move(type)));
        if (!Match(TokenType::Comma)) break;
        if (parenthesized && Check(TokenType::RParen)) break;
    } while (true);
    if (parenthesized && Consume(TokenType::RParen,
                                 "')' after destructuring bindings") == nullptr)
        return nullptr;
    const bool inferred = Match(TokenType::DeclareAssign);
    if (!inferred && Consume(TokenType::Assign,
                             "'=' after destructuring bindings") == nullptr)
        return nullptr;
    auto value = ParseExpression();
    if (value == nullptr) return nullptr;
    const Token* end = Consume(TokenType::SemiColon, "';' after destructuring");
    return std::make_unique<DestructureStatement>(
        source::SourceRange{
            start, end == nullptr ? value->Range().end : end->range.end},
        std::move(bindings), std::move(value), inferred);
}

std::vector<std::unique_ptr<VariableDeclarationStatement>>
Parser::ParseVariableDeclarationStatements() {
    struct ParsedVariable {
        std::string name;
        source::SourceRange nameRange;
        std::unique_ptr<Expression> initializer;
        bool implicitlyDefaulted;
    };

    const source::SourceLocation start = Current().range.start;
    std::unique_ptr<TypeNode> type;
    if (IsInferredVariableDeclaration()) {
        const Token name = Advance();
        Advance();
        auto initializer = ParseExpression();
        if (initializer == nullptr) return {};
        const Token* semicolon =
            Consume(TokenType::SemiColon, "';' after variable declaration");
        const source::SourceLocation end = semicolon == nullptr
                                               ? initializer->Range().end
                                               : semicolon->range.end;
        std::vector<std::unique_ptr<VariableDeclarationStatement>> result;
        result.push_back(std::make_unique<VariableDeclarationStatement>(
            source::SourceRange{start, end}, nullptr, name.value,
            std::move(initializer), name.range));
        return result;
    }

    type = ParseType();
    if (type == nullptr) return {};

    std::vector<ParsedVariable> variables;
    do {
        const Token* name = Consume(TokenType::Identifier, "variable name");
        if (name == nullptr) return {};
        bool hasInitializer = Match(TokenType::Assign);
        std::unique_ptr<Expression> initializer;
        if (hasInitializer) {
            initializer = ParseExpression();
            if (initializer == nullptr) return {};
        } else {
            initializer = std::make_unique<LiteralExpression>(
                name->range, TokenType::None, "none");
        }
        variables.push_back({name->value, name->range, std::move(initializer),
                             !hasInitializer});
    } while (Match(TokenType::Comma));

    const Token* semicolon =
        Consume(TokenType::SemiColon, "';' after variable declaration");
    const source::SourceLocation end =
        semicolon == nullptr ? variables.back().initializer->Range().end
                             : semicolon->range.end;
    std::vector<std::unique_ptr<VariableDeclarationStatement>> result;
    result.reserve(variables.size());
    for (std::size_t index = 0; index < variables.size(); ++index) {
        ParsedVariable& variable = variables[index];
        result.push_back(std::make_unique<VariableDeclarationStatement>(
            source::SourceRange{index == 0 ? start : variable.nameRange.start,
                                end},
            CloneType(*type), std::move(variable.name),
            std::move(variable.initializer), variable.nameRange, false,
            variable.implicitlyDefaulted));
    }
    return result;
}

std::unique_ptr<AlsoClause> Parser::ParseAlsoClause() {
    const Token& alsoToken = Advance();
    if (Check(TokenType::LCurly)) {
        _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                            Current().range,
                            "expected a condition after 'also'");
        ParseBlockStatement();
        return nullptr;
    }

    std::unique_ptr<Expression> condition = ParseExpression();
    if (condition == nullptr) {
        return nullptr;
    }
    std::unique_ptr<BlockStatement> body = ParseBlockStatement();
    if (body == nullptr) {
        return nullptr;
    }
    const source::SourceLocation end = body->Range().end;
    return std::make_unique<AlsoClause>(
        source::SourceRange{alsoToken.range.start, end}, std::move(condition),
        std::move(body));
}

std::unique_ptr<ConditionalBranch> Parser::ParseConditionalBranch(
    source::SourceLocation start) {
    std::unique_ptr<Expression> condition = ParseExpression();
    if (condition == nullptr) {
        return nullptr;
    }
    std::unique_ptr<BlockStatement> body = ParseBlockStatement();
    if (body == nullptr) {
        return nullptr;
    }

    source::SourceLocation end = body->Range().end;
    std::unique_ptr<AlsoClause> alsoClause;
    if (Check(TokenType::Also)) {
        alsoClause = ParseAlsoClause();
        if (alsoClause != nullptr) {
            end = alsoClause->Range().end;
        }
    }

    while (Check(TokenType::Also)) {
        _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                            Current().range,
                            "a branch may have only one 'also' clause");
        std::unique_ptr<AlsoClause> extraClause = ParseAlsoClause();
        if (extraClause != nullptr) {
            end = extraClause->Range().end;
        }
    }

    return std::make_unique<ConditionalBranch>(
        source::SourceRange{start, end}, std::move(condition), std::move(body),
        std::move(alsoClause));
}

std::unique_ptr<IfStatement> Parser::ParseIfStatement() {
    const Token& ifToken = Advance();
    std::unique_ptr<ConditionalBranch> primaryBranch =
        ParseConditionalBranch(ifToken.range.start);
    if (primaryBranch == nullptr) {
        return nullptr;
    }

    source::SourceLocation end = primaryBranch->Range().end;
    std::vector<std::unique_ptr<ConditionalBranch>> elseIfBranches;
    std::unique_ptr<BlockStatement> elseBody;

    while (Check(TokenType::Else)) {
        const Token& elseToken = Advance();
        if (Match(TokenType::If)) {
            std::unique_ptr<ConditionalBranch> branch =
                ParseConditionalBranch(elseToken.range.start);
            if (branch == nullptr) {
                return nullptr;
            }
            end = branch->Range().end;
            elseIfBranches.push_back(std::move(branch));
            continue;
        }

        elseBody = ParseBlockStatement();
        if (elseBody != nullptr) {
            end = elseBody->Range().end;
        }
        break;
    }

    return std::make_unique<IfStatement>(
        source::SourceRange{ifToken.range.start, end}, std::move(primaryBranch),
        std::move(elseIfBranches), std::move(elseBody));
}

std::unique_ptr<WhileStatement> Parser::ParseWhileStatement() {
    const Token& whileToken = Advance();
    std::unique_ptr<Expression> condition = ParseExpression();
    if (condition == nullptr) return nullptr;

    std::unique_ptr<BlockStatement> body = ParseBlockStatement();
    if (body == nullptr) return nullptr;

    source::SourceLocation end = body->Range().end;
    std::unique_ptr<AlsoClause> alsoClause;
    if (Check(TokenType::Also)) {
        alsoClause = ParseAlsoClause();
        if (alsoClause != nullptr) end = alsoClause->Range().end;
    }

    while (Check(TokenType::Also)) {
        _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                            Current().range,
                            "a while loop may have only one 'also' clause");
        std::unique_ptr<AlsoClause> extraClause = ParseAlsoClause();
        if (extraClause != nullptr) end = extraClause->Range().end;
    }

    return std::make_unique<WhileStatement>(
        source::SourceRange{whileToken.range.start, end}, std::move(condition),
        std::move(body), std::move(alsoClause));
}

std::unique_ptr<Statement> Parser::ParseLoopStatement() {
    const Token& keyword = Advance();
    std::vector<std::unique_ptr<Statement>> statements;
    if (!Match(TokenType::SemiColon)) {
        if (StartsType() || IsInferredVariableDeclaration()) {
            auto initializers = ParseVariableDeclarationStatements();
            if (initializers.empty()) return nullptr;
            for (auto& initializer : initializers)
                statements.push_back(std::move(initializer));
        } else {
            auto initializer = ParseExpression();
            if (initializer == nullptr) return nullptr;
            const source::SourceRange range = initializer->Range();
            statements.push_back(std::make_unique<ExpressionStatement>(
                range, std::move(initializer)));
            if (Consume(TokenType::SemiColon, "';' after loop initializer") ==
                nullptr)
                return nullptr;
        }
    }
    std::unique_ptr<Expression> condition;
    if (Check(TokenType::SemiColon))
        condition = std::make_unique<LiteralExpression>(
            Current().range, TokenType::True, "true");
    else
        condition = ParseExpression();
    if (condition == nullptr ||
        Consume(TokenType::SemiColon, "';' after loop condition") == nullptr)
        return nullptr;
    std::unique_ptr<Expression> update;
    if (!Check(TokenType::LCurly)) {
        update = ParseExpression();
        if (update == nullptr) return nullptr;
    }
    auto body = ParseBlockStatement();
    if (body == nullptr) return nullptr;
    const source::SourceRange range{keyword.range.start, body->Range().end};
    statements.push_back(std::make_unique<WhileStatement>(
        range, std::move(condition), std::move(body), nullptr,
        std::move(update)));
    return std::make_unique<BlockStatement>(range, std::move(statements));
}

std::unique_ptr<RangeStatement> Parser::ParseRangeStatement() {
    const Token& keyword = Advance();
    const bool pair = Match(TokenType::LParen);
    const bool typed = StartsType();
    std::vector<std::unique_ptr<TypeNode>> types;
    std::vector<const Token*> names;
    for (std::size_t binding = 0; binding < (pair ? 2u : 1u); ++binding) {
        types.push_back(typed ? ParseType() : nullptr);
        if (typed && types.back() == nullptr) return nullptr;
        const Token* name =
            Consume(TokenType::Identifier, "range binding name");
        if (name == nullptr) return nullptr;
        names.push_back(name);
        if (pair && binding == 0 &&
            Consume(TokenType::Comma, "',' between range bindings") == nullptr)
            return nullptr;
    }
    if (pair &&
        Consume(TokenType::RParen, "')' after range bindings") == nullptr)
        return nullptr;
    if (Consume(typed ? TokenType::Assign : TokenType::DeclareAssign,
                typed ? "'=' after typed range bindings"
                      : "':=' after inferred range bindings") == nullptr)
        return nullptr;
    if (Consume(TokenType::Range, "'range' before array expression") == nullptr)
        return nullptr;
    auto source = ParseExpression();
    if (source == nullptr) return nullptr;
    const source::SourceRange sourceRange = source->Range();
    auto body = ParseBlockStatement();
    if (body == nullptr) return nullptr;
    const source::SourceRange range{keyword.range.start, body->Range().end};
    std::vector<const AstNode*> syntaxChildren;
    for (const auto& type : types)
        if (type) syntaxChildren.push_back(type.get());
    syntaxChildren.push_back(source.get());
    syntaxChildren.push_back(body.get());
    // '$' cannot occur in source identifiers, so these names cannot collide.
    const std::string suffix = std::to_string(_rangeId++);
    const std::string sourceName = "$range" + suffix;
    const std::string cursorName = "$cursor" + suffix;
    const auto Name = [&](const std::string& name) {
        return std::make_unique<NameExpression>(sourceRange, name);
    };
    const auto RangeIndex = [&]() {
        std::vector<std::unique_ptr<Expression>> arguments;
        arguments.push_back(Name(cursorName));
        return std::make_unique<MemberCallExpression>(
            sourceRange, Name(sourceName), "$range_index", sourceRange,
            std::move(arguments));
    };
    std::vector<std::unique_ptr<Statement>> outer;
    auto snapshot = std::make_unique<VariableDeclarationStatement>(
        sourceRange, nullptr, sourceName, std::move(source), sourceRange, true);
    const VariableDeclarationStatement* sourceDeclaration = snapshot.get();
    outer.push_back(std::move(snapshot));
    outer.push_back(std::make_unique<VariableDeclarationStatement>(
        range, std::make_unique<TypeNode>(range, PrimitiveType::USize),
        cursorName,
        std::make_unique<LiteralExpression>(range, TokenType::NumberLiteral,
                                            "0"),
        range));
    std::vector<std::unique_ptr<Statement>> iteration;
    const VariableDeclarationStatement* indexBinding = nullptr;
    for (std::size_t binding = 0; binding < names.size(); ++binding) {
        std::unique_ptr<Expression> value;
        if (binding == 0) {
            value = RangeIndex();
            // A typed index uses a checked-at-analysis conversion. The cursor
            // itself remains usize even when the source exposes another index
            // type or the explicit binding is narrower.
            if (types[binding] != nullptr) {
                value = std::make_unique<CastExpression>(
                    names[binding]->range, std::move(value),
                    CloneType(*types[binding]));
            }
        } else {
            value = std::make_unique<IndexExpression>(
                sourceRange, Name(sourceName), RangeIndex(), true);
        }
        auto declaration = std::make_unique<VariableDeclarationStatement>(
            names[binding]->range, std::move(types[binding]),
            names[binding]->value == "_"
                ? "$discard" + suffix + "." + std::to_string(binding)
                : names[binding]->value,
            std::move(value), names[binding]->range);
        if (binding == 0) indexBinding = declaration.get();
        iteration.push_back(std::move(declaration));
    }
    iteration.push_back(std::move(body));
    auto length = std::make_unique<MemberCallExpression>(
        sourceRange, Name(sourceName), "len", sourceRange,
        std::vector<std::unique_ptr<Expression>>{});
    auto condition = std::make_unique<BinaryExpression>(
        range, Name(cursorName), TokenType::Less,
        std::make_unique<CastExpression>(
            sourceRange, std::move(length),
            std::make_unique<TypeNode>(sourceRange, PrimitiveType::USize)));
    auto update = std::make_unique<UnaryExpression>(range, TokenType::Increment,
                                                    Name(cursorName));
    outer.push_back(std::make_unique<WhileStatement>(
        range, std::move(condition),
        std::make_unique<BlockStatement>(range, std::move(iteration)), nullptr,
        std::move(update)));
    return std::make_unique<RangeStatement>(
        range, std::make_unique<BlockStatement>(range, std::move(outer)),
        sourceDeclaration, indexBinding, std::move(syntaxChildren));
}

std::unique_ptr<ProceedStatement> Parser::ParseProceedStatement() {
    const Token& keyword = Advance();
    const Token* semicolon =
        Consume(TokenType::SemiColon, "';' after 'proceed'");
    const source::SourceLocation end =
        semicolon == nullptr ? keyword.range.end : semicolon->range.end;
    return std::make_unique<ProceedStatement>(
        source::SourceRange{keyword.range.start, end});
}

std::unique_ptr<BreakStatement> Parser::ParseBreakStatement() {
    const Token& keyword = Advance();
    const Token* semicolon = Consume(TokenType::SemiColon, "';' after 'break'");
    const source::SourceLocation end =
        semicolon == nullptr ? keyword.range.end : semicolon->range.end;
    return std::make_unique<BreakStatement>(
        source::SourceRange{keyword.range.start, end});
}

std::unique_ptr<JumpToStatement> Parser::ParseJumpToStatement() {
    const Token& keyword = Advance();
    const Token* position = Consume(TokenType::Identifier, "position name");
    if (position == nullptr) return nullptr;
    const Token* semicolon =
        Consume(TokenType::SemiColon, "';' after position name");
    const source::SourceLocation end =
        semicolon == nullptr ? position->range.end : semicolon->range.end;
    return std::make_unique<JumpToStatement>(
        source::SourceRange{keyword.range.start, end}, position->value,
        position->range);
}

std::unique_ptr<PositionStatement> Parser::ParsePositionStatement() {
    const Token& hash = Advance();
    const Token* name =
        Consume(TokenType::Identifier, "position name after '#'");
    if (name == nullptr) return nullptr;
    return std::make_unique<PositionStatement>(
        source::SourceRange{hash.range.start, name->range.end}, name->value,
        name->range);
}

std::unique_ptr<ReturnStatement> Parser::ParseReturnStatement() {
    const Token& returnToken = Advance();
    std::unique_ptr<Expression> expression;
    if (!Check(TokenType::SemiColon)) {
        expression = ParseExpression();
    }

    const Token* semicolon =
        Consume(TokenType::SemiColon, "';' after return statement");
    const source::SourceLocation end =
        semicolon == nullptr ? Current().range.start : semicolon->range.end;
    return std::make_unique<ReturnStatement>(
        source::SourceRange{returnToken.range.start, end},
        std::move(expression));
}

std::unique_ptr<Expression> Parser::ParseExpression() {
    return ParseAssignmentExpression();
}

std::unique_ptr<Expression> Parser::ParseAssignmentExpression() {
    std::unique_ptr<Expression> target = ParseBinaryExpression(1);
    if (target == nullptr ||
        (!Check(TokenType::Assign) && !Check(TokenType::AddAssign) &&
         !Check(TokenType::SubAssign) && !Check(TokenType::MulAssign) &&
         !Check(TokenType::DivAssign) && !Check(TokenType::XorAssign))) {
        return target;
    }
    const TokenType operation = Advance().type;

    const source::SourceRange targetRange = target->Range();
    const Expression* place = target.get();
    while (place->Kind() == AstNodeKind::ParenthesizedExpression) {
        place = &static_cast<const ParenthesizedExpression&>(*place).Inner();
    }
    const bool dereference =
        place->Kind() == AstNodeKind::UnaryExpression &&
        static_cast<const UnaryExpression&>(*place).OperatorType() ==
            TokenType::Mul;
    if (place->Kind() != AstNodeKind::NameExpression &&
        place->Kind() != AstNodeKind::MemberAccessExpression &&
        place->Kind() != AstNodeKind::IndexExpression &&
        place->Kind() != AstNodeKind::MemberCallExpression && !dereference) {
        _diagnostics.Report(
            diagnostics::DiagnosticCode::InvalidAssignmentTarget, targetRange,
            "expression is not a valid assignment target");
    }

    std::unique_ptr<Expression> value = ParseAssignmentExpression();
    if (value == nullptr) {
        return target;
    }

    return std::make_unique<AssignmentExpression>(
        source::SourceRange{targetRange.start, value->Range().end},
        std::move(target), std::move(value), operation);
}

int Parser::BinaryPrecedence(TokenType type) const {
    switch (type) {
        case TokenType::Or:
            return 1;
        case TokenType::And:
            return 2;
        case TokenType::BitOr:
            return 3;
        case TokenType::Xor:
            return 4;
        case TokenType::Ampersand:
            return 5;
        case TokenType::Equal:
        case TokenType::NotEqual:
        case TokenType::StrictEqual:
        case TokenType::StrictNotEqual:
            return 6;
        case TokenType::Less:
        case TokenType::LessEqual:
        case TokenType::Greater:
        case TokenType::GreaterEqual:
            return 7;
        case TokenType::ShiftLeft:
        case TokenType::ShiftRight:
            return 8;
        case TokenType::Add:
        case TokenType::Sub:
            return 9;
        case TokenType::Mul:
        case TokenType::Div:
        case TokenType::Mod:
            return 10;
        default:
            return 0;
    }
}

int Parser::UnaryPrecedence(TokenType type) const {
    switch (type) {
        case TokenType::Add:
        case TokenType::Sub:
        case TokenType::Bang:
        case TokenType::BitNot:
        case TokenType::Mul:
        case TokenType::Ampersand:
            return 11;
        default:
            return 0;
    }
}

std::unique_ptr<Expression> Parser::ParseBinaryExpression(
    int minimumPrecedence) {
    std::unique_ptr<Expression> left = ParseUnaryExpression();
    if (left == nullptr) {
        return nullptr;
    }

    while (true) {
        const int precedence = BinaryPrecedence(Current().type);
        if (precedence < minimumPrecedence) {
            break;
        }

        const Token& operatorToken = Advance();
        std::unique_ptr<Expression> right =
            ParseBinaryExpression(precedence + 1);
        if (right == nullptr) {
            return left;
        }

        const source::SourceRange range{left->Range().start,
                                        right->Range().end};
        left = std::make_unique<BinaryExpression>(
            range, std::move(left), operatorToken.type, std::move(right));
    }

    return left;
}

std::unique_ptr<Expression> Parser::ParseUnaryExpression() {
    if (Check(TokenType::Try)) {
        const auto start = Advance().range.start;
        auto operand = ParseUnaryExpression();
        if (!operand) return nullptr;
        source::SourceLocation end = operand->Range().end;
        std::unique_ptr<VariableDeclarationStatement> peekBinding;
        std::unique_ptr<BlockStatement> peekBody;
        if (Match(TokenType::Peek)) {
            if (!Check(TokenType::LCurly)) {
                const Token* name = Consume(TokenType::Identifier,
                                            "error binding after 'peek'");
                if (name == nullptr) return nullptr;
                std::unique_ptr<TypeNode> type;
                source::SourceLocation bindingEnd = name->range.end;
                if (Match(TokenType::As)) {
                    type = ParseType();
                    if (type == nullptr) return nullptr;
                    bindingEnd = type->Range().end;
                }
                peekBinding = std::make_unique<VariableDeclarationStatement>(
                    source::SourceRange{name->range.start, bindingEnd},
                    std::move(type), name->value, nullptr, name->range);
            }
            peekBody = ParseBlockStatement();
            if (peekBody == nullptr) return nullptr;
            end = peekBody->Range().end;
        }
        const source::SourceRange range{start, end};
        return std::make_unique<TryExpression>(range, std::move(operand),
                                               std::move(peekBinding),
                                               std::move(peekBody));
    }
    // Compose >>- only in prefix position. Infix x>>-y keeps its existing
    // ShiftRight/Sub tokenization, including when there is no whitespace.
    const bool symbolicSpawn = Check(TokenType::ShiftRight) &&
        Peek(1).type == TokenType::Sub &&
        Current().range.end.offset == Peek(1).range.start.offset;
    if (Check(TokenType::Shoot) || symbolicSpawn) {
        source::SourceRange operation = Advance().range;
        if (symbolicSpawn) operation.end = Advance().range.end;
        std::unique_ptr<Expression> operand = ParseUnaryExpression();
        if (!operand) return nullptr;
        const source::SourceRange range{operation.start, operand->Range().end};
        return std::make_unique<SpawnExpression>(range, std::move(operand), operation);
    }
    if (UnaryPrecedence(Current().type) == 0) {
        return ParsePostfixExpression();
    }

    const Token& operatorToken = Advance();
    TokenType operation = operatorToken.type;
    if (operation == TokenType::Ampersand && Check(TokenType::Identifier) &&
        Current().value == "raw") {
        Advance();
        operation = TokenType::RawAddress;
    }
    std::unique_ptr<Expression> operand = ParseUnaryExpression();
    if (operand == nullptr) {
        return nullptr;
    }

    return std::make_unique<UnaryExpression>(
        source::SourceRange{operatorToken.range.start, operand->Range().end},
        operation, std::move(operand));
}

std::unique_ptr<Expression> Parser::ParsePostfixExpression() {
    std::unique_ptr<Expression> expression = ParsePrimaryExpression();
    if (expression == nullptr) {
        return nullptr;
    }

    while (true) {
        if (expression->Kind() == AstNodeKind::NameExpression &&
            (static_cast<const NameExpression&>(*expression).Name() == "new" ||
             static_cast<const NameExpression&>(*expression).Name() ==
                 "__storage_new" ||
             static_cast<const NameExpression&>(*expression).Name() ==
                 "__hash") &&
            Match(TokenType::Less)) {
            auto type = ParseType(true);
            if (!type || !ConsumeTypeArgumentClose("'>' after intrinsic type"))
                return expression;
            const bool isCrashable = Match(TokenType::Bang);
            if (!Consume(TokenType::LParen, "'(' after typed intrinsic"))
                return expression;
            source::SourceLocation end = expression->Range().end;
            std::vector<bool> expandedArguments;
            auto arguments = ParseArgumentList(end, &expandedArguments);
            expression = std::make_unique<CallExpression>(
                source::SourceRange{expression->Range().start, end},
                std::move(expression), std::move(arguments), std::move(type),
                std::move(expandedArguments), isCrashable);
            continue;
        }
        if (expression->Kind() == AstNodeKind::NameExpression &&
            Check(TokenType::Less)) {
            std::size_t offset = 0;
            if (ScanTypeArguments(offset) &&
                (Peek(offset).type == TokenType::LParen ||
                 (Peek(offset).type == TokenType::Bang &&
                  Peek(offset + 1).type == TokenType::LParen) ||
                 Peek(offset).type == TokenType::Scope ||
                 Peek(offset).type == TokenType::SemiColon ||
                 Peek(offset).type == TokenType::Comma ||
                 Peek(offset).type == TokenType::RParen ||
                 Peek(offset).type == TokenType::RBracket ||
                 Peek(offset).type == TokenType::RCurly)) {
                static_cast<NameExpression&>(*expression).typeArguments =
                    ParseTypeArguments();
                continue;
            }
        }
        if (Check(TokenType::Increment) || Check(TokenType::Decrement)) {
            const Token& operation = Advance();
            expression = std::make_unique<UnaryExpression>(
                source::SourceRange{expression->Range().start,
                                    operation.range.end},
                operation.type, std::move(expression));
            continue;
        }
        if (Match(TokenType::As)) {
            std::unique_ptr<TypeNode> targetType = ParseType();
            if (targetType == nullptr) return expression;
            const source::SourceLocation end = targetType->Range().end;
            expression = std::make_unique<CastExpression>(
                source::SourceRange{expression->Range().start, end},
                std::move(expression), std::move(targetType));
            continue;
        }

        if (Check(TokenType::Dot) || Check(TokenType::Arrow) ||
            Check(TokenType::Scope)) {
            const TokenType access = Advance().type;
            const Token* member = nullptr;
            // Shoot is an operator only at an operand start. Qualified member
            // names remain identifiers in this position.
            if (Check(TokenType::Identifier) || Check(TokenType::String) ||
                Check(TokenType::Shoot)) {
                member = &Advance();
            } else {
                member =
                    Consume(TokenType::Identifier, "member name after '.'");
            }
            if (member == nullptr) return expression;
            if (access == TokenType::Dot && member->value == "await") {
                const bool forwardsFailure = Match(TokenType::Question);
                const source::SourceRange operation{
                    member->range.start, forwardsFailure
                                             ? _tokens[_position - 1].range.end
                                             : member->range.end};
                const source::SourceRange range{expression->Range().start,
                                                operation.end};
                expression = std::make_unique<AwaitExpression>(
                    range, std::move(expression), operation, forwardsFailure);
                continue;
            }
            if (member->value == "isof" && Match(TokenType::Less)) {
                std::unique_ptr<TypeNode> target = ParseType();
                if (target == nullptr) return expression;
                const Token* close =
                    ConsumeTypeArgumentClose("'>' after isof target");
                const source::SourceLocation end =
                    close == nullptr ? target->Range().end : close->range.end;
                expression = std::make_unique<IsOfExpression>(
                    source::SourceRange{expression->Range().start, end},
                    std::move(expression), std::move(target));
                continue;
            }
            if (member->value == "cast" && Match(TokenType::Less)) {
                std::unique_ptr<TypeNode> targetType = ParseType();
                if (targetType == nullptr) return expression;
                const Token* close =
                    ConsumeTypeArgumentClose("'>' after cast type");
                const source::SourceLocation end = close == nullptr
                                                       ? targetType->Range().end
                                                       : close->range.end;
                expression = std::make_unique<CastExpression>(
                    source::SourceRange{expression->Range().start, end},
                    std::move(expression), std::move(targetType));
                continue;
            }
            std::vector<std::unique_ptr<TypeNode>> typeArguments;
            std::size_t argumentEnd = 0;
            if (Check(TokenType::Less) && ScanTypeArguments(argumentEnd) &&
                (Peek(argumentEnd).type == TokenType::LParen ||
                 (Peek(argumentEnd).type == TokenType::Bang &&
                  Peek(argumentEnd + 1).type == TokenType::LParen)))
                typeArguments = ParseTypeArguments();
            const bool isCrashable =
                Check(TokenType::Bang) && Peek(1).type == TokenType::LParen;
            if (isCrashable) Advance();
            if (!Match(TokenType::LParen)) {
                expression = std::make_unique<MemberAccessExpression>(
                    source::SourceRange{expression->Range().start,
                                        member->range.end},
                    std::move(expression), member->value, member->range,
                    access);
                continue;
            }
            source::SourceLocation end = member->range.end;
            std::vector<bool> expandedArguments;
            std::vector<std::unique_ptr<Expression>> arguments =
                ParseArgumentList(end, &expandedArguments);
            // Reference member spelling shares the dereference AST, including
            // its lvalue, borrowing, and code-generation behavior.
            if (access == TokenType::Arrow && member->value == "deref" &&
                typeArguments.empty() && arguments.empty()) {
                expression = std::make_unique<UnaryExpression>(
                    source::SourceRange{expression->Range().start, end},
                    TokenType::Mul, std::move(expression), true);
                continue;
            }
            expression = std::make_unique<MemberCallExpression>(
                source::SourceRange{expression->Range().start, end},
                std::move(expression), member->value, member->range,
                std::move(arguments), access, std::move(expandedArguments),
                isCrashable);
            static_cast<MemberCallExpression&>(*expression).typeArguments =
                std::move(typeArguments);
            continue;
        }

        if (Match(TokenType::LBracket)) {
            std::unique_ptr<Expression> index;
            if (!Check(TokenType::Colon)) {
                index = ParseExpression();
                if (index == nullptr) return expression;
            }
            if (Match(TokenType::Colon)) {
                std::unique_ptr<Expression> upper;
                if (!Check(TokenType::RBracket)) {
                    upper = ParseExpression();
                    if (upper == nullptr) return expression;
                }
                const Token* close =
                    Consume(TokenType::RBracket, "']' after slice bounds");
                const source::SourceLocation end =
                    close == nullptr ? Current().range.start : close->range.end;
                expression = std::make_unique<SliceExpression>(
                    source::SourceRange{expression->Range().start, end},
                    std::move(expression), std::move(index), std::move(upper));
                continue;
            }
            const Token* close =
                Consume(TokenType::RBracket, "']' after index");
            const source::SourceLocation end =
                close == nullptr ? index->Range().end : close->range.end;
            expression = std::make_unique<IndexExpression>(
                source::SourceRange{expression->Range().start, end},
                std::move(expression), std::move(index));
            continue;
        }

        const bool isCrashable =
            Check(TokenType::Bang) && Peek(1).type == TokenType::LParen;
        if (isCrashable) Advance();
        if (!Match(TokenType::LParen)) break;
        source::SourceLocation end = expression->Range().end;
        std::vector<bool> expandedArguments;
        std::vector<std::unique_ptr<Expression>> arguments =
            ParseArgumentList(end, &expandedArguments);
        expression = std::make_unique<CallExpression>(
            source::SourceRange{expression->Range().start, end},
            std::move(expression), std::move(arguments), nullptr,
            std::move(expandedArguments), isCrashable);
    }

    return expression;
}

std::vector<std::unique_ptr<Expression>> Parser::ParseArgumentList(
    source::SourceLocation& end, std::vector<bool>* expandedArguments) {
    std::vector<std::unique_ptr<Expression>> arguments;
    while (!Check(TokenType::RParen) && !IsAtEnd() &&
           !Check(TokenType::RCurly) && !Check(TokenType::LCurly) &&
           !StartsTopLevelOnlyDeclaration()) {
        std::unique_ptr<Expression> argument = ParseExpression();
        if (argument == nullptr) {
            while (!IsAtEnd() && !Check(TokenType::Comma) &&
                   !Check(TokenType::RParen) && !Check(TokenType::SemiColon) &&
                   !Check(TokenType::RCurly) && !Check(TokenType::LCurly) &&
                   !StartsTopLevelOnlyDeclaration()) {
                Advance();
            }
        } else {
            end = argument->Range().end;
            const bool expanded = Check(TokenType::Ellipsis);
            if (expanded) end = Advance().range.end;
            arguments.push_back(std::move(argument));
            if (expandedArguments != nullptr)
                expandedArguments->push_back(expanded);
        }

        if (Match(TokenType::Comma)) {
            if (Check(TokenType::RParen)) {
                _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                                    Current().range,
                                    "expected an argument after ','");
            }
            continue;
        }
        if (!Check(TokenType::RParen)) {
            _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                                Current().range,
                                "expected ',' or ')' after argument");
            while (!IsAtEnd() && !Check(TokenType::RParen) &&
                   !Check(TokenType::SemiColon) && !Check(TokenType::RCurly) &&
                   !Check(TokenType::LCurly) &&
                   !StartsTopLevelOnlyDeclaration()) {
                Advance();
            }
        }
        break;
    }

    const Token* closeParen = Consume(TokenType::RParen, "')' after arguments");
    if (closeParen != nullptr) end = closeParen->range.end;
    return arguments;
}

bool Parser::IsAnonymousFunctionStart() const {
    std::size_t offset = 0;
    while (Peek(offset).type == TokenType::Unsafe ||
           Peek(offset).type == TokenType::Once)
        ++offset;
    if (Peek(offset).type == TokenType::LBracket) {
        std::size_t depth = 0;
        do {
            const TokenType token = Peek(offset).type;
            if (token == TokenType::EOF_TOKEN) return false;
            if (token == TokenType::LBracket) ++depth;
            if (token == TokenType::RBracket && --depth == 0) {
                ++offset;
                break;
            }
            ++offset;
        } while (true);
    }
    if (Peek(offset).type != TokenType::LParen) return false;

    std::size_t depth = 0;
    do {
        const TokenType token = Peek(offset).type;
        if (token == TokenType::EOF_TOKEN) return false;
        if (token == TokenType::LParen) ++depth;
        if (token == TokenType::RParen && --depth == 0)
            return Peek(offset + 1).type == TokenType::FatArrow;
        ++offset;
    } while (true);
}

std::unique_ptr<Expression> Parser::ParseAnonymousFunctionExpression() {
    const Token& first = Current();
    const source::SourceLocation start = first.range.start;
    bool isUnsafe = false;
    bool isOnce = false;
    while (Check(TokenType::Unsafe) || Check(TokenType::Once)) {
        const Token& modifier = Advance();
        bool& present = modifier.type == TokenType::Unsafe ? isUnsafe : isOnce;
        if (present)
            _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                                modifier.range,
                                "duplicate anonymous function modifier '" +
                                    modifier.value + "'");
        present = true;
    }
    const bool explicitCaptureList = Match(TokenType::LBracket);
    std::vector<std::unique_ptr<AnonymousFunctionExpression::Capture>> captures;
    if (explicitCaptureList) {
        while (!Check(TokenType::RBracket) && !IsAtEnd()) {
            AnonymousFunctionExpression::CaptureMode captureMode;
            const Token* mode = nullptr;
            if (Check(TokenType::Identifier) && Current().value == "copy") {
                mode = &Advance();
                captureMode = AnonymousFunctionExpression::CaptureMode::Copy;
            } else if (Check(TokenType::Lend)) {
                mode = &Advance();
                captureMode = AnonymousFunctionExpression::CaptureMode::Lend;
            } else if (Check(TokenType::Own)) {
                mode = &Advance();
                captureMode = AnonymousFunctionExpression::CaptureMode::Own;
            } else if (Check(TokenType::Ampersand)) {
                mode = &Advance();
                captureMode =
                    Match(TokenType::Const)
                        ? AnonymousFunctionExpression::CaptureMode::
                              ConstReference
                        : AnonymousFunctionExpression::CaptureMode::Reference;
            } else {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::UnexpectedToken,
                    Current().range,
                    "expected 'copy', '&', '&const', 'lend', or 'own' before "
                    "a captured name");
                return nullptr;
            }
            const Token* name =
                Consume(TokenType::Identifier, "captured variable name");
            if (name == nullptr) return nullptr;
            captures.push_back(
                std::make_unique<AnonymousFunctionExpression::Capture>(
                    source::SourceRange{mode->range.start, name->range.end},
                    captureMode, name->value, name->range));
            if (!Match(TokenType::Comma)) break;
        }
        if (Consume(TokenType::RBracket,
                    "']' after anonymous function capture list") == nullptr)
            return nullptr;
    }
    if (Consume(TokenType::LParen,
                "'(' before anonymous function parameters") == nullptr)
        return nullptr;

    std::vector<std::unique_ptr<Parameter>> parameters;
    std::optional<bool> typedParameters;
    while (!Check(TokenType::RParen) && !IsAtEnd()) {
        std::size_t typeEnd = 0;
        const bool typed =
            ScanType(typeEnd) && Peek(typeEnd).type == TokenType::Identifier;
        if (typedParameters.has_value() && *typedParameters != typed)
            _diagnostics.Report(
                diagnostics::DiagnosticCode::UnexpectedToken, Current().range,
                "anonymous function parameters must be either all typed or "
                "all inferred");
        typedParameters = typedParameters.value_or(typed);

        const source::SourceLocation parameterStart = Current().range.start;
        std::unique_ptr<TypeNode> type;
        if (typed)
            type = ParseType(true, true, true);
        else
            type = std::make_unique<TypeNode>(Current().range,
                                              PrimitiveType::Void);
        if (type == nullptr) return nullptr;
        const Token* name =
            Consume(TokenType::Identifier, "anonymous function parameter name");
        if (name == nullptr) return nullptr;
        parameters.push_back(std::make_unique<Parameter>(
            source::SourceRange{parameterStart, name->range.end},
            std::move(type), name->value, name->range));
        if (!Match(TokenType::Comma)) break;
    }
    if (Consume(TokenType::RParen, "')' after anonymous function parameters") ==
            nullptr ||
        Consume(TokenType::FatArrow,
                "'=>' after anonymous function parameters") == nullptr)
        return nullptr;

    std::vector<std::unique_ptr<TypeNode>> results;
    source::SourceRange resultRange = Current().range;
    const bool inferredSignature = !Check(TokenType::LParen);
    if (!inferredSignature) {
        const Token& open = Advance();
        resultRange = open.range;
        while (!Check(TokenType::RParen) && !IsAtEnd()) {
            auto result = ParseType(true, false, true);
            if (result == nullptr) return nullptr;
            results.push_back(std::move(result));
            if (!Match(TokenType::Comma)) break;
        }
        const Token* close =
            Consume(TokenType::RParen, "')' after anonymous function results");
        if (close == nullptr) return nullptr;
        resultRange.end = close->range.end;
    }

    if ((inferredSignature && typedParameters.value_or(false)) ||
        (!inferredSignature && typedParameters.has_value() &&
         !*typedParameters))
        _diagnostics.Report(
            diagnostics::DiagnosticCode::UnexpectedToken, first.range,
            inferredSignature
                ? "contextually inferred anonymous functions use bare "
                  "parameter names"
                : "explicit anonymous functions require a type for every "
                  "parameter");

    std::vector<std::string> borrowSources;
    std::vector<source::SourceRange> borrowSourceRanges;
    if (!ParseBorrowSources(parameters, borrowSources, borrowSourceRanges))
        return nullptr;
    if (inferredSignature && !borrowSources.empty())
        _diagnostics.Report(
            diagnostics::DiagnosticCode::UnexpectedToken,
            borrowSourceRanges.front(),
            "a contextually inferred anonymous function inherits its borrow "
            "contract");

    auto body = ParseBlockStatement();
    if (body == nullptr) return nullptr;
    const source::SourceRange range{start, body->Range().end};
    std::unique_ptr<TypeNode> returnType;
    if (inferredSignature || results.empty()) {
        returnType =
            std::make_unique<TypeNode>(resultRange, PrimitiveType::Void);
    } else if (results.size() == 1) {
        returnType = std::move(results.front());
    } else {
        returnType =
            std::make_unique<TypeNode>(resultRange, std::move(results));
    }

    std::vector<FunctionModifier> modifiers;
    if (isUnsafe) modifiers.push_back(FunctionModifier::Unsafe);
    if (isOnce) modifiers.push_back(FunctionModifier::Once);
    const std::string name =
        "$anon" + _anonymousFunctionPrefix + std::to_string(_rangeId++);
    auto function = std::make_unique<FunctionDeclaration>(
        range, std::move(modifiers), std::move(returnType), name,
        std::move(parameters), std::move(body), first.range, "",
        std::move(borrowSources), std::move(borrowSourceRanges));
    return std::make_unique<AnonymousFunctionExpression>(
        range, std::move(function), std::move(captures), inferredSignature,
        explicitCaptureList);
}

std::optional<Parser::ParsedArrayLength> Parser::ParseArrayLength() {
    if (Check(TokenType::Identifier)) {
        const Token& first = Advance();
        ParsedArrayLength result{0, first.value, first.range};
        if (_importAliases.contains(result.name) && Match(TokenType::Scope)) {
            const Token* member = Consume(
                TokenType::Identifier,
                "module constant name after array-length qualifier");
            if (member == nullptr) return std::nullopt;
            result.name += "::" + member->value;
            result.range.end = member->range.end;
        }
        return result;
    }
    const Token* count = Consume(
        TokenType::NumberLiteral,
        "nonnegative integer literal or module constant array length");
    if (count == nullptr) return std::nullopt;
    std::uint64_t length = 0;
    if (!ParseUnsignedIntegerLiteral(count->value, length)) {
        _diagnostics.Report(diagnostics::DiagnosticCode::InvalidArrayLength,
                            count->range, "array length is too large");
        return std::nullopt;
    }
    return ParsedArrayLength{length, {}, count->range};
}

std::unique_ptr<Expression> Parser::ParseArrayExpression() {
    const source::SourceLocation start = Advance().range.start;
    std::vector<std::unique_ptr<Expression>> elements;
    bool repeat = false;
    std::uint64_t length = 0;
    std::string lengthName;
    source::SourceRange lengthRange;
    if (!Check(TokenType::RBracket)) {
        for (;;) {
            std::unique_ptr<Expression> element = ParseExpression();
            if (element == nullptr) return nullptr;
            elements.push_back(std::move(element));
            if (elements.size() == 1 && Match(TokenType::SemiColon)) {
                const std::optional<ParsedArrayLength> count =
                    ParseArrayLength();
                if (!count.has_value()) return nullptr;
                repeat = true;
                length = count->value;
                lengthName = count->name;
                lengthRange = count->range;
                break;
            }
            if (!Match(TokenType::Comma) || Check(TokenType::RBracket)) break;
        }
    }
    const Token* close =
        Consume(TokenType::RBracket, "']' after array initializer");
    if (close == nullptr) return nullptr;
    return std::make_unique<ArrayExpression>(
        source::SourceRange{start, close->range.end}, std::move(elements),
        repeat, length, std::move(lengthName), lengthRange);
}

std::unique_ptr<Expression> Parser::ParseMatchExpression() {
    const Token& keyword = Advance();
    std::unique_ptr<Expression> value = ParseExpression();
    if (value == nullptr) return nullptr;
    if (!Consume(TokenType::LCurly, "'{' after match value")) return nullptr;

    std::vector<std::unique_ptr<MatchArm>> arms;
    while (!Check(TokenType::RCurly) && !IsAtEnd()) {
        const Token* first =
            Consume(TokenType::Identifier, "enum pattern or '_' in match arm");
        if (first == nullptr) return nullptr;

        const bool wildcard = first->value == "_";
        std::string enumName;
        std::string variant;
        source::SourceRange patternRange = first->range;
        if (!wildcard) {
            enumName = first->value;
            if (_importAliases.contains(enumName) && Match(TokenType::Scope)) {
                const Token* name = Consume(TokenType::Identifier,
                                            "enum name after module qualifier");
                if (name == nullptr) return nullptr;
                enumName += "::" + name->value;
                patternRange.end = name->range.end;
            }
            if (!Consume(TokenType::Dot, "'.' between enum and variant"))
                return nullptr;
            const Token* member =
                Consume(TokenType::Identifier, "enum variant in match arm");
            if (member == nullptr) return nullptr;
            variant = member->value;
            patternRange.end = member->range.end;
        }

        if (!Consume(TokenType::FatArrow, "'=>' after match pattern"))
            return nullptr;
        std::unique_ptr<Expression> result = ParseExpression();
        if (result == nullptr) return nullptr;
        const source::SourceRange armRange{patternRange.start,
                                           result->Range().end};
        arms.push_back(std::make_unique<MatchArm>(
            armRange, wildcard, std::move(enumName), std::move(variant),
            patternRange, std::move(result)));

        if (!Match(TokenType::Comma)) {
            if (!Check(TokenType::RCurly))
                Consume(TokenType::Comma, "',' between match arms");
            break;
        }
    }

    const Token* close = Consume(TokenType::RCurly, "'}' after match arms");
    const source::SourceLocation end =
        close == nullptr ? value->Range().end : close->range.end;
    return std::make_unique<MatchExpression>(
        source::SourceRange{keyword.range.start, end}, std::move(value),
        std::move(arms));
}

std::unique_ptr<Expression> Parser::ParsePrimaryExpression() {
    const Token& token = Current();
    if (IsAnonymousFunctionStart()) return ParseAnonymousFunctionExpression();
    switch (token.type) {
        case TokenType::Build: {
            Advance();
            auto type = ParseType();
            if (!type) return nullptr;
            auto body = ParseBlockStatement();
            if (!body) return nullptr;
            const source::SourceRange range{token.range.start,
                                            body->Range().end};
            return std::make_unique<BuildExpression>(range, std::move(type),
                                                     std::move(body));
        }
        case TokenType::Match:
            return ParseMatchExpression();
        case TokenType::LBracket:
            return ParseArrayExpression();
        case TokenType::NumberLiteral:
        case TokenType::FloatLiteral:
        case TokenType::StringLiteral:
        case TokenType::CharLiteral:
        case TokenType::True:
        case TokenType::False:
        case TokenType::None:
        case TokenType::Null:
            Advance();
            return std::make_unique<LiteralExpression>(token.range, token.type,
                                                       token.value);
        case TokenType::I8:
        case TokenType::I16:
        case TokenType::I32:
        case TokenType::I64:
        case TokenType::ISize:
        case TokenType::U8:
        case TokenType::U16:
        case TokenType::U32:
        case TokenType::U64:
        case TokenType::USize:
        case TokenType::F32:
        case TokenType::F64:
            // Primitive type names are expressions only as the receiver of a
            // contextual type property such as `i32.max_value` or `f32.nan`.
            if (Peek(1).type != TokenType::Dot) {
                _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                                    token.range, "expected an expression");
                return nullptr;
            }
            Advance();
            return std::make_unique<NameExpression>(token.range, token.value);
        case TokenType::Identifier: {
            Advance();
            std::string name = token.value;
            auto range = token.range;
            if (_importAliases.contains(name) && Match(TokenType::Scope)) {
                const Token* member =
                    Consume(TokenType::Identifier,
                            "declaration name after module qualifier");
                if (!member) return nullptr;
                name += "::" + member->value;
                range.end = member->range.end;
            }
            return std::make_unique<NameExpression>(range, name);
        }
        case TokenType::LParen: {
            const Token& openParen = Advance();
            std::unique_ptr<Expression> expression = ParseExpression();
            if (expression == nullptr) {
                return nullptr;
            }
            if (Match(TokenType::Comma)) {
                std::vector<std::unique_ptr<Expression>> elements;
                elements.push_back(std::move(expression));
                while (!Check(TokenType::RParen)) {
                    auto element = ParseExpression();
                    if (element == nullptr) return nullptr;
                    elements.push_back(std::move(element));
                    if (!Match(TokenType::Comma)) break;
                }
                const Token* close =
                    Consume(TokenType::RParen, "')' after tuple expression");
                if (close == nullptr) return nullptr;
                if (elements.size() < 2) {
                    ReportUnexpectedToken(
                        "after tuple expression: at least two elements are "
                        "required");
                    return nullptr;
                }
                return std::make_unique<TupleExpression>(
                    source::SourceRange{openParen.range.start,
                                        close->range.end},
                    std::move(elements));
            }
            const Token* closeParen =
                Consume(TokenType::RParen, "')' after expression");
            const source::SourceLocation end = closeParen == nullptr
                                                   ? expression->Range().end
                                                   : closeParen->range.end;
            return std::make_unique<ParenthesizedExpression>(
                source::SourceRange{openParen.range.start, end},
                std::move(expression));
        }
        default:
            _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                                token.range, "expected an expression");
            return nullptr;
    }
}

void Parser::SynchronizeTopLevel() {
    // Parse() guarantees progress if a failed declaration consumed nothing.
    // Keep a following declaration's first token after a partially parsed one.
    while (!IsAtEnd() && !StartsType() && !StartsTopLevelOnlyDeclaration() &&
           !Check(TokenType::Const)) {
        Advance();
    }
}

void Parser::SynchronizeStatement() {
    if (!IsAtEnd() && !Check(TokenType::RCurly) &&
        !StartsTopLevelOnlyDeclaration())
        Advance();
    while (!IsAtEnd() && !Check(TokenType::SemiColon) &&
           !Check(TokenType::RCurly) && !StartsTopLevelOnlyDeclaration()) {
        Advance();
    }
    Match(TokenType::SemiColon);
}

void Parser::ParseHeader() {
    if (_headerParsed) return;
    _headerParsed = true;
    auto& moduleName = _moduleName;
    auto& imports = _imports;
    if (Check(TokenType::Private) && Peek(1).type == TokenType::Module) {
        Advance();
        _modulePrivate = true;
    }
    const bool hasModuleDeclaration = Match(TokenType::Module);
    if (hasModuleDeclaration) {
        const Token* name = Consume(TokenType::Identifier, "module name");
        if (name) moduleName = name->value;
        Consume(TokenType::SemiColon, "';' after module declaration");
    }
    const auto isIdentifier = [&](std::size_t offset, std::string_view value) {
        return Peek(offset).type == TokenType::Identifier &&
               Peek(offset).value == value;
    };
    const auto startsNamespaceAttachment = [&] {
        if (!isIdentifier(0, "under")) return false;
        // `under namespace` is the contextual header phrase. Preserve the
        // focused missing-keyword diagnostic for the unambiguous malformed
        // shape `under root::...` and the missing-module diagnostic without
        // reserving `under` globally.
        return isIdentifier(1, "namespace") ||
               (Peek(1).type == TokenType::Identifier &&
                Peek(2).type == TokenType::Scope);
    };
    while (startsNamespaceAttachment()) {
        const Token& under = Advance();
        NamespaceAttachment attachment;
        attachment.range.start = under.range.start;
        if (isIdentifier(0, "namespace"))
            Advance();
        else
            _diagnostics.Report(diagnostics::DiagnosticCode::ExpectedToken,
                                Current().range,
                                "expected 'namespace' after 'under', found '" +
                                    Current().value + "'");
        const Token* first =
            Consume(TokenType::Identifier, "namespace attachment root");
        if (first) {
            attachment.path.push_back(first->value);
            attachment.segmentRanges.push_back(first->range);
        }
        while (Match(TokenType::Scope)) {
            const Token* segment =
                Consume(TokenType::Identifier, "namespace path segment");
            if (!segment) break;
            attachment.path.push_back(segment->value);
            attachment.segmentRanges.push_back(segment->range);
        }
        const Token* semicolon = Consume(
            TokenType::SemiColon, "';' after namespace attachment clause");
        attachment.range.end =
            semicolon ? semicolon->range.end : Current().range.start;
        if (_namespaceAttachment) {
            _diagnostics.Report(
                diagnostics::DiagnosticCode::DuplicateDeclaration,
                attachment.range, "duplicate 'under namespace' clause");
        } else {
            _namespaceAttachment = std::move(attachment);
        }
    }
    if (_namespaceAttachment && !hasModuleDeclaration)
        _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                            _namespaceAttachment->range,
                            "'under namespace' requires a module declaration");
    if (Check(TokenType::At) && Peek(1).type == TokenType::Identifier &&
        Peek(1).value == "imports") {
        Advance();
        const Token* directive =
            Consume(TokenType::Identifier, "imports after '@'");
        if (!directive || directive->value != "imports")
            ReportUnexpectedToken("in @imports directive");
        while (Match(TokenType::Scope)) {
            Import import;
            import.range.start = Current().range.start;
            const Token* segment =
                Consume(TokenType::Identifier, "import path");
            if (!segment) break;
            import.path.push_back(segment->value);
            // A new entry's ':: root' or ':: lib' is distinguished from a
            // path separator by its reserved import-root segment.
            while (Check(TokenType::Scope) &&
                   Peek(1).type == TokenType::Identifier &&
                   Peek(1).value != "root" && Peek(1).value != "lib") {
                Advance();
                import.path.push_back(Advance().value);
            }
            const bool selection =
                Check(TokenType::Scope) && (Peek(1).type == TokenType::Mul ||
                                            Peek(1).type == TokenType::LCurly);
            if (selection) Advance();
            if (selection && Match(TokenType::LCurly)) {
                do {
                    const Token* name =
                        Consume(TokenType::Identifier, "selected module name");
                    if (!name) break;
                    Import selected = import;
                    selected.path.push_back(name->value);
                    selected.alias = name->value;
                    if (name->value == "root" || name->value == "lib")
                        ReportUnexpectedToken("reserved import path word");
                    if (Match(TokenType::As)) {
                        const Token* alias =
                            Consume(TokenType::Identifier, "import alias");
                        if (!alias) break;
                        selected.alias = alias->value;
                        selected.explicitAlias = true;
                    }
                    selected.range.end = Current().range.start;
                    imports.push_back(std::move(selected));
                } while (Match(TokenType::Comma));
                Consume(TokenType::RCurly, "'}' after selected modules");
            } else {
                import.wildcard = selection && Match(TokenType::Mul);
                if (!import.wildcard) {
                    import.alias = import.path.back();
                    if (Match(TokenType::As)) {
                        const Token* alias =
                            Consume(TokenType::Identifier, "import alias");
                        if (!alias) break;
                        import.alias = alias->value;
                        import.explicitAlias = true;
                    }
                }
                import.range.end = Current().range.start;
                imports.push_back(std::move(import));
            }
        }
        if (imports.empty())
            ReportUnexpectedToken("in empty @imports directive");
        Consume(TokenType::SemiColon, "';' after imports block");
        if (moduleName.empty())
            _diagnostics.Report(diagnostics::DiagnosticCode::UnexpectedToken,
                                directive ? directive->range : Current().range,
                                "@imports requires a module declaration");
    }

    for (const auto& import : imports) {
        const auto minimum = import.path[0] == "lib" ? 3u : 2u;
        if ((import.path[0] != "root" && import.path[0] != "lib") ||
            import.path.size() + (import.wildcard ? 1u : 0u) < minimum)
            _diagnostics.Report(
                diagnostics::DiagnosticCode::UnexpectedToken, import.range,
                "imports require root::<module> or lib::<library>::<module>");
    }
}

void Parser::SetImports(std::vector<Import> imports) {
    _imports = std::move(imports);
}

std::unique_ptr<CompilationUnit> Parser::Parse() {
    const source::SourceLocation start = _tokens.front().range.start;
    ParseHeader();
    std::map<std::string, bool> aliases;
    for (const auto& import : _imports) {
        if (import.wildcard) continue;
        const auto [previous, inserted] =
            aliases.emplace(import.alias, import.explicitAlias);
        (void)_importAliases.insert(import.alias);
        if (!inserted && (import.explicitAlias || previous->second))
            _diagnostics.Report(
                diagnostics::DiagnosticCode::DuplicateDeclaration, import.range,
                "duplicate import alias '" + import.alias + "'");
    }
    std::vector<std::unique_ptr<Declaration>> declarations;
    std::vector<ForeignSource> foreignSources;
    while (!IsAtEnd()) {
        const std::size_t startPosition = _position;
        if (Check(TokenType::ForeignBlock)) {
            const Token& token = Advance();
            const std::size_t languageEnd = token.value.find('\0');
            const std::size_t lineEnd =
                languageEnd == std::string::npos
                    ? std::string::npos
                    : token.value.find('\0', languageEnd + 1);
            if (languageEnd == std::string::npos ||
                lineEnd == std::string::npos) {
                _diagnostics.Report(
                    diagnostics::DiagnosticCode::UnexpectedToken, token.range,
                    "malformed foreign source block");
            } else {
                const std::string language = token.value.substr(0, languageEnd);
                ForeignLanguage kind;
                bool supported = true;
                if (language == "c")
                    kind = ForeignLanguage::C;
                else if (language == "asm")
                    kind = ForeignLanguage::Assembly;
                else {
                    supported = false;
                    _diagnostics.Report(
                        diagnostics::DiagnosticCode::UnexpectedToken,
                        token.range,
                        "unsupported foreign language '" + language +
                            "'; expected 'c' or 'asm'");
                }
                if (supported) {
                    std::uint32_t bodyLine = token.range.start.line;
                    try {
                        bodyLine = static_cast<std::uint32_t>(
                            std::stoul(token.value.substr(
                                languageEnd + 1, lineEnd - languageEnd - 1)));
                    } catch (...) {
                    }
                    foreignSources.push_back({kind,
                                              token.value.substr(lineEnd + 1),
                                              token.range, bodyLine});
                }
            }
            Match(TokenType::SemiColon);
            continue;
        }
        std::unique_ptr<Declaration> declaration = ParseDeclaration();
        if (declaration != nullptr) {
            declarations.push_back(std::move(declaration));
        } else {
            SynchronizeTopLevel();
        }
        if (_position == startPosition && !IsAtEnd()) {
            Advance();
        }
    }

    auto unit = std::make_unique<CompilationUnit>(
        source::SourceRange{start, Current().range.end},
        std::move(declarations));
    unit->moduleName = std::move(_moduleName);
    unit->privateModule = _modulePrivate;
    unit->namespaceAttachment = std::move(_namespaceAttachment);
    unit->imports = std::move(_imports);
    unit->foreignSources = std::move(foreignSources);
    return unit;
}

}  // namespace flecha::core
