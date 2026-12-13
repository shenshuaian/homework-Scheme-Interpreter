#include "Reader.h"
#include "Exception.h"

#include <charconv>
#include <stdexcept>

namespace Lexer {
    bool validSymbol(const std::string&)
    {
        // TODO Reader: Which ordinary and peculiar identifiers are valid?
        throw std::logic_error("Reader identifier recognition is not implemented");
    }

    bool CharSets::is_digit(char ch)
    {
        // TODO Reader: Which characters are ASCII decimal digits?
        return ch-'0'>=0&&'9'-ch>=0;
    }

    bool CharSets::is_hex_digit(char ch)
    {
        // TODO Reader: Which characters are hexadecimal digits?
        return (ch-'0'>=0&&'9'-ch>=0)||(ch-'a'>=0&&'f'-ch>=0)||(ch-'A'>=0||'F'-ch>=0);
    }

    bool CharSets::is_initial(char ch)
    {
        // TODO Reader: Which characters may begin an identifier?
        std::string s="!$%&*/:<=>?^_~";
        for(auto x:s)
        {
            if(x==ch)
            return true;
        }
        return (ch-'a'>=0&&'z'-ch>=0)||(ch-'A'>=0&&'Z'-ch>=0);
    }

    bool CharSets::is_special_subsequent(char ch)
    {
        // TODO Reader: Which punctuation may follow an identifier's first character?
        return (ch=='+')||(ch=='-')||(ch=='.')||(ch=='@');
    }

    bool CharSets::is_peculiar_identifier(char ch)
    {
        // TODO Reader: Which single special characters are identifiers?
        return (ch=='+')||(ch=='-');
    }

    bool CharSets::is_delimiter(char ch)
    {
        switch (ch)
        {
            case ' ':case'\t':case'\n':case'\r':case'\f':case '\v':
            case '(': case ')': case '"': case ';':
                return true;
            default:
                return false;
        }
    }

    bool digit_check(size_t t, char ch)
    {
        // TODO Reader: How should a digit be checked against the selected radix?
        if(t==2)
        {
            std::string s="01";
            return !s.find(ch)==std::string::npos;
        }
        else if(t==10)
        {
            std::string s="0123456789";
            return !s.find(ch)==std::string::npos;
        }
        else if(t==16)
        {
            std::string s="0123456789ABCDEF";
            return !s.find(ch)==std::string::npos;
        }
        return false;
    }

    std::optional<std::variant<int, std::pair<int, int>>> validNumber(const std::string& s)
    {
        const char* first = s.data();
        const char* end = first + s.size();
        int radix = 10;
        if (s.size() >= 2 && s[0] == '#')
        {
            switch (s[1])
            {
                case 'b': case 'B': radix = 2; break;
                case 'o': case 'O': radix = 8; break;
                case 'd': case 'D': break;
                case 'x': case 'X': radix = 16; break;
                default: return std::nullopt;
            }
            first += 2;
        }

        if (first!=end&&*first=='+')
        {
            ++first;
            if (first != end && *first == '-') return std::nullopt;
        }

        int numerator;
        const auto [next, numerator_error] = std::from_chars(first,end,numerator,radix);
        if (numerator_error != std::errc{}) return std::nullopt;
        if (next == end) return numerator;
        if (*next != '/') return std::nullopt;

        int denominator;
        const auto [last, denominator_error] = std::from_chars(next + 1, end, denominator, radix);
        if(denominator_error!=std::errc{}||last!=end||denominator<=0)
            return std::nullopt;
        return std::pair{numerator,denominator};
    }
}

namespace Reader {
    CharStream::CharStream(std::istream& input) : in_(input) {}

    int CharStream::peek() const
    {
        return in_.peek();
    }

    int CharStream::get()
    {
        const int character = in_.get();
        if (character == '\n') ++line_;
        return character;
    }

    Datum read_datum(CharStream& stream)
    {
        // TODO Reader: How should atoms, lists, comments, and abbreviations be read?
        include/Reader.hskip_ignored(stream);
    const int ch=stream.peek();
    switch(ch)
    {
        case EOF:
            throw SchemeException::Reader_Error("Expected a datum");
        case ')':
            throw SchemeException::Reader_Error("Unexpected ')'");
        case '(':
            stream.get();
            return read_list(stream);
        case '"':
            stream.get();
            return read_string(stream);
        case '\'':
            stream.get();
            return read_quote(stream);
        default:
            return read_atom(stream);
    }

    }
}
