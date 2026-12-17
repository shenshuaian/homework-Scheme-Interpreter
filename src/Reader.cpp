#include "Reader.h"
#include "Exception.h"

#include <charconv>
#include <numeric>
#include <stdexcept>
#include <cctype>

namespace Lexer {
    bool validSymbol(const std::string& token)
    {
        // TODO Reader: Which ordinary and peculiar identifiers are valid?
        if(token.empty())
        return false;
        if(token=="..."||(token.size()==1&&CharSets::is_peculiar_identifier(token.front())))
        return true;
        if(!CharSets::is_initial(token.front()))
        return false;
        for(auto c:token)
        {
            if(!CharSets::is_initial(c)&&!CharSets::is_special_subsequent(c)&&!CharSets::is_digit(c))
            return false;
        }
        return true;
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
            case '(': case ')': case '"': case ';': case '\'':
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
                case 'b': radix = 2; break;
                case 'o': radix = 8; break;
                case 'd': break;
                case 'x': radix = 16; break;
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
        const int divisor =
            static_cast<int>(std::gcd(static_cast<long long>(numerator), denominator));
        return std::pair{numerator / divisor, denominator / divisor};
    }
}

namespace Reader {
    static Datum read_list(CharStream& stream);
    static Datum read_string(CharStream& stream);
    static Datum read_quote(CharStream& stream);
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

    static void skip_ignored(CharStream& stream)
    {
        for (int ch = stream.peek(); ch != EOF; ch = stream.peek()) {
            if (std::isspace(static_cast<unsigned char>(ch))) {
                stream.get();
            } 
            else if (ch == ';') {
                while ((ch = stream.get())!= EOF && ch != '\n' && ch != '\r') 
                {}
            } 
            else {
                return;
            }
        }
    }

    static Datum read_atom(CharStream& stream,std::string token)
    {
        for (int ch = stream.peek(); ch != EOF; ch = stream.peek()) {
            if (Lexer::CharSets::is_delimiter(static_cast<char>(ch)))
                break;
            token += static_cast<char>(stream.get());
        }

        if (token == "#t" || token == "#f")
            return Datum(new BooleanDatum(token == "#t"));

        if (const auto number = Lexer::validNumber(token)) {
            if (const auto* integer = std::get_if<int>(&*number))
                return Datum(new IntegerDatum(*integer));

            const auto fraction = std::get<std::pair<int, int>>(*number);
            return Datum(new RationalNumberDatum(fraction));
        }

        if(Lexer::validSymbol(token))
        return Datum(new SymbolDatum(token));
        throw SchemeException::Reader_Error("Invalid or unsupported atom: " + token);
    }

    

    Datum read_datum(CharStream& stream)
    {
        // TODO Reader: How should atoms, lists, comments, and abbreviations be read?
        skip_ignored(stream);
        const int ch = stream.peek();
        switch (ch) {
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
        case '#':{
            stream.get();
            if(stream.peek()!='\\')
            {
                return read_atom(stream,"#");
            }
            stream.get();
            const int ch=stream.get();
            if(ch==EOF)
            {
                throw SchemeException::Reader_Error("Expected a character after #\\");

            }
            return Datum(new CharacterDatum(static_cast<char>(ch)));
        }

       
        default:
            return read_atom(stream, "");
        }
    }

    Datum read_quote(CharStream& stream)
    {
        Datum quoted=read_datum(stream);
        Datum end=new PairDatum({quoted,NilAccessor::nil_datum()});
        Datum start=new SymbolDatum("quote");
        return Datum(new PairDatum({start,end}));
    }

    static Datum read_list(CharStream& stream)
    {
        std::vector<Datum> elements;
        Datum tail=NilAccessor::nil_datum();
        while(true)
        {
            skip_ignored(stream);
            const int ch=stream.peek();

            if(ch==')')
            break;
            if(ch==EOF)
            throw SchemeException::Reader_Error("Unclosed list");

            if(ch=='.')
            {
                stream.get();
                const int next=stream.peek();
                if(next!=EOF&&!Lexer::CharSets::is_delimiter(static_cast<char>(next))){
                    elements.push_back(read_atom(stream,"."));
                    continue;
                }
                
                if(elements.empty())
                throw SchemeException::Reader_Error("Dot needs a preceding element");

                tail=read_datum(stream);
                skip_ignored(stream);
                if(stream.peek()!=')')
                throw SchemeException::Reader_Error("Expected ')' after dotted tail");
                break;
            }
            elements.push_back(read_datum(stream));

        }
        stream.get();
        for (auto it = elements.rbegin(); it != elements.rend(); ++it)
        tail = Datum(new PairDatum({*it, tail}));
 
        return tail;
    }

    static Datum read_string(CharStream& stream)
    {
        std::string value;
        for(int ch=stream.get();ch!=EOF;ch=stream.get())
        {
            if(ch=='"')
            return Datum(new StringDatum(value));
            if(ch=='\\')
            {
                ch=stream.get();
                if(ch==EOF)
                throw SchemeException::Reader_Error("Unclosed string");

                if(ch=='n')
                {
                    value+='\n';
                    continue;
                }
                if(ch=='t')
                {
                    value+='\t';
                    continue;
                }
                if(ch!='"'&&ch!='\\')
                {
                    throw SchemeException::Reader_Error("Unsupported string escape");
                }
               
            }
            

            value += static_cast<char>(ch);
        }
        throw SchemeException::Reader_Error("Unclosed string");
    }
  
}
