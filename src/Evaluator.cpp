#include "Evaluator.h"
#include "Analyzer.h"
#include "Exception.h"

#include <iostream>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace {
    [[noreturn]] void evaluation_not_implemented()
    {
        throw std::logic_error("TODO Evaluation: evaluator is not implemented");
    }
}

namespace Evaluator {
    EvalResult::EvalResult(Datum value) : result(std::move(value)) {}
    EvalResult::EvalResult(TailCall call) : result(std::move(call)) {}
    EvalResult EvalResult::tail_call(Datum procedure, std::vector<Datum> arguments,
                                     std::shared_ptr<Env> environment)
    {
        return TailCall{std::move(procedure), std::move(arguments), std::move(environment)};
    }

    ProcedureDatum::ProcedureDatum(Datum_Type type) : DatumBase(type) {}
    void ProcedureDatum::write(std::ostream& output) const { output << "#<procedure>"; }

    PrimitiveProcedure::PrimitiveProcedure(
        std::string name, std::function<Datum(const std::vector<Datum>&)> function)
        : ProcedureDatum(Datum_Type::D_Primitive), name(std::move(name)),
          function(std::move(function)) {}
    EvalResult PrimitiveProcedure::apply(const std::vector<Datum>& arguments, Env& env) const
    {
        // TODO Evaluation: validate arguments and invoke the primitive.
        return function(arguments);
    }

    ClosureProcedure::ClosureProcedure(std::vector<std::string> parameters,
                                       std::optional<std::string> rest_parameter,
                                       std::vector<ASTNode> body,
                                       std::shared_ptr<Env> captured_environment)
        : ProcedureDatum(Datum_Type::D_Closure), parameters(std::move(parameters)),
          rest_parameter(std::move(rest_parameter)), body(std::move(body)),
          captured_environment(std::move(captured_environment)) {}
    EvalResult ClosureProcedure::apply(const std::vector<Datum>& arguments, Env&) const
    {
        // TODO Evaluation: bind arguments in the captured lexical environment.
        const auto fixed_count=parameters.size();
        if(arguments.size()<fixed_count||!rest_parameter&&arguments.size()!=fixed_count)
        throw SchemeException::Evaluator_Error("Wrong number of arguments");
        auto call_env=std::make_shared<Env> (captured_environment);
        for(int i=0;i<fixed_count;i++)
        call_env->add(arguments[i]);
        if(rest_parameter)
        {
            Datum rest=NilAccessor::nil_datum();
            for(int i=arguments.size();i>fixed_count;i--)
            {
                rest=Datum(new PairDatum({arguments[i-1],rest}));

            }
            call_env->add(std::move(rest));
        }

        for(int i=0;i+1<body.size();i++)
        evaluate(*body[i],*call_env,false);

        return body.back()->eval(*call_env, true);

    }
    Datum evaluate(const ASTNodeBase& node, Env& env, bool tail_position)
    {
        // TODO Evaluation: evaluate an AST, including tail calls if implemented.
        auto evaluated=node.eval(env,tail_position);
        const Datum* value=std::get_if<Datum>(&evaluated.result);
        if (value != nullptr)
            return *value;
        throw SchemeException::Evaluator_Error("Tail calls are not implemented");
    }

    Datum apply(const Datum& procedure, const std::vector<Datum>& arguments, Env& env)
    {
        // TODO Evaluation: validate and invoke a procedure.
        const auto* call=dynamic_cast<const ProcedureDatum*>(procedure.base.get());
        if(!call)
        throw SchemeException::Evaluator_Error("Expected a procedure");

        auto evaluated=call->apply(arguments,env);
        const Datum* value=std::get_if<Datum>(&evaluated.result);
        if (value !=nullptr)
            return *value;
        throw SchemeException::Evaluator_Error("Tail calls are not implemented");
    }

    static bool equal_datum(const Datum& left, const Datum& right)
    {
        if (left.base == right.base)
            return true;

        const auto left_type = left.getType();
        const auto right_type = right.getType();
        const auto is_number = [](Datum_Type type) {
            return type == Datum_Type::D_Integer || type == Datum_Type::D_Rational;
        };
        if (is_number(left_type) && is_number(right_type)) {
            const auto to_fraction = [](const Datum& number) -> std::pair<int, int> {
                if (number.getType() == Datum_Type::D_Integer)
                    return {static_cast<const IntegerDatum&>(*number.base).value, 1};

                return static_cast<const RationalNumberDatum&>(*number.base).value;
            };
            const auto [a, b] = to_fraction(left);
            const auto [c, d] = to_fraction(right);
            return static_cast<long long>(a) * d == static_cast<long long>(b) * c;
        }

        if (left_type != right_type)
            return false;

        switch (left_type) {
        case Datum_Type::D_Pair: {
            const auto& [left_car, left_cdr] =
                static_cast<const PairDatum&>(*left.base).value;
            const auto& [right_car, right_cdr] =
                static_cast<const PairDatum&>(*right.base).value;
            return equal_datum(left_car, right_car) && equal_datum(left_cdr, right_cdr);
        }
        case Datum_Type::D_NIL:
            return true;
        case Datum_Type::D_String:
            return static_cast<const StringDatum&>(*left.base).value ==
                   static_cast<const StringDatum&>(*right.base).value;
        case Datum_Type::D_Character:
            return static_cast<const CharacterDatum&>(*left.base).value ==
                   static_cast<const CharacterDatum&>(*right.base).value;
        case Datum_Type::D_Boolean:
            return static_cast<const BooleanDatum&>(*left.base).value ==
                   static_cast<const BooleanDatum&>(*right.base).value;
        case Datum_Type::D_Symbol:
            return static_cast<const SymbolDatum&>(*left.base).value ==
                   static_cast<const SymbolDatum&>(*right.base).value;
        default:
            return false;
        }
    }
    
    std::shared_ptr<Env> make_global_environment(CompileEnv& compile_env)
    {
        // TODO Evaluation: install primitive names and values in matching slots.
        auto env=std::make_shared<Env>();
        const auto install =[&](const std::string& name,std::function<Datum(const std::vector<Datum>&)>function)
        {
            Datum procedure(new PrimitiveProcedure(name,std::move(function)));
            compile_env.add(name);
            env->add(std::move(procedure));
        };
        install("cons",[](const std::vector<Datum>& args)
    {
        if(args.size()!=2)
        throw SchemeException::Evaluator_Error("cons expects two arguments");
        return Datum(new PairDatum({args[0],args[1]}));
    });

        install("list",[](const std::vector<Datum>& args){
            Datum result=NilAccessor::nil_datum();
            for(auto it=args.rbegin();it!=args.rend();it++)
            {
                result=Datum(new PairDatum({*it,result}));
            }
            return result;
        });

        install("car",[](const std::vector<Datum>& args){
            if(args.size()!=1||args[0].getType()!=Datum_Type::D_Pair)
            {
                throw SchemeException::Evaluator_Error("car expects one pair");
            }
            return static_cast<const PairDatum&>(*args[0].base).value.first;
        });

        install("cdr",[](const std::vector<Datum>& args){
            if(args.size()!=1||args[0].getType()!=Datum_Type::D_Pair)
            {
                throw SchemeException::Evaluator_Error("cdr expects one pair");
            }
            return static_cast<const PairDatum&>(*args[0].base).value.second;
        });

        install("pair?", [](const std::vector<Datum>& args) {
            if (args.size() != 1)
                throw SchemeException::Evaluator_Error("pair? expects one argument");
            return Datum(new BooleanDatum(args[0].getType() == Datum_Type::D_Pair));
        });

        install("null?", [](const std::vector<Datum>& args) {
            if (args.size() != 1)
                throw SchemeException::Evaluator_Error("null? expects one argument");
            return Datum(new BooleanDatum(args[0].getType() == Datum_Type::D_NIL));
        });

        install("list?", [](const std::vector<Datum>& args) {
            if (args.size() != 1)
                throw SchemeException::Evaluator_Error("list? expects one argument");

            const Datum* current = &args[0];
            while (current->getType() == Datum_Type::D_Pair)
                current = &static_cast<const PairDatum&>(*current->base).value.second;

            return Datum(new BooleanDatum(current->getType() == Datum_Type::D_NIL));
        });

        install("boolean?",[](const std::vector<Datum>& args){
            if(args.size()!=1)
            throw SchemeException::Evaluator_Error("boolean? expects one argument");

            return Datum(new BooleanDatum(args[0].getType() == Datum_Type::D_Boolean));
        });

        install("not",[](const std::vector<Datum>& args){
            if(args.size()!=1)
            throw SchemeException::Evaluator_Error("not expects one argument");
            const auto& value=args[0];
            const bool _false=value.getType()==Datum_Type::D_Boolean&&!static_cast<const BooleanDatum&>(*value.base).value;
            return Datum(new BooleanDatum(_false));
        });

        install("number?",[](const std::vector<Datum>& args){
            if(args.size()!=1)
            throw SchemeException::Evaluator_Error("number? expects one argument");
            const auto type = args[0].getType();
            return Datum(new BooleanDatum(type == Datum_Type::D_Integer ||
                                          type == Datum_Type::D_Rational));
        });

        install("symbol?",[](const std::vector<Datum>& args){
            if(args.size()!=1)
            throw SchemeException::Evaluator_Error("symbol? expects one argument");

             return Datum(new BooleanDatum(args[0].getType()==Datum_Type::D_Symbol));
        });

        install("equal?",[](const std::vector<Datum>& args){
            if(args.size()!=2)
            throw SchemeException::Evaluator_Error("equal? expects two arguments");

            return Datum(new BooleanDatum(equal_datum(args[0],args[1])));
        });

        install("eq?",[](const std::vector<Datum>& args){
            if(args.size()!=2)
            throw SchemeException::Evaluator_Error("eq? expects two arguments");
            const auto& l=args[0];
            const auto& r=args[1];
            auto lt=l.getType();
            auto rt=r.getType();
            if(lt!=rt)
            return Datum(new BooleanDatum(false));
            else
            {
                if(lt==Datum_Type::D_Integer||lt==Datum_Type::D_Boolean||lt==Datum_Type::D_Symbol)
                {
                    return Datum(new BooleanDatum(equal_datum(l,r)));
                }
                else
                return Datum(new BooleanDatum(l.base==r.base));
            }
            
        });

        install("write", [](const std::vector<Datum>& args) {
            if (args.size() != 1)
                throw SchemeException::Evaluator_Error("write expects one argument");

            args[0].base->write(std::cout);
            return Datum(new VoidDatum());
        });

        install("newline", [](const std::vector<Datum>& args) {
            if (!args.empty())
                throw SchemeException::Evaluator_Error("newline expects no arguments");

            std::cout << '\n';
            return Datum(new VoidDatum());
        });

        return env;


    }
}
