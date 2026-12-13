#include "Analyzer.h"
#include "Exception.h"

#include <utility>

namespace AST {
    ASTNode::ASTNode(ASTNodeBase* value) : root(value) {}
    ASTNode::ASTNode(std::shared_ptr<ASTNodeBase> value) : root(std::move(value)) {}
    ASTNodeBase* ASTNode::operator->() const { return root.get(); }
    ASTNodeBase& ASTNode::operator*() const { return *root; }
    ASTNodeBase* ASTNode::get() const { return root.get(); }
}

class IfNode final:public AST::ASTNodeBase {
        AST::ASTNode condition;
        AST::ASTNode then_branch;
        std::optional<AST::ASTNode> else_branch;

    public:
        IfNode(AST::ASTNode condition,AST::ASTNode then_branch,std::optional<AST::ASTNode> else_branch)
            :condition(std::move(condition)),
             then_branch(std::move(then_branch)),
             else_branch(std::move(else_branch))
        {
        }

        Evaluator::EvalResult eval(Frame::Env& env,bool tail_position) const override
        {
            using namespace Datum_Utility;

            const Datum result=Evaluator::evaluate(*condition,env,false);
            const bool is_false=result.getType()==Datum_Type::D_Boolean&&!static_cast<const BooleanDatum&>(*result.base).value;

            if(!is_false)
                return then_branch->eval(env,tail_position);

            if(else_branch)
                return (*else_branch)->eval(env,tail_position);

            return Datum(new VoidDatum());
        }
    };

class BeginNode final:public AST::ASTNodeBase{
    std::vector<AST::ASTNode> body;
    public:
    explicit BeginNode(std::vector<AST::ASTNode> body):body(std::move(body))
    {}

    
    Evaluator::EvalResult eval(Frame::Env& env,bool tail_position) const override
    {
        for(std::size_t i=0;i+1<body.size();++i)
        {
            Evaluator::evaluate(*body[i],env,false);
        }

        return body.back()->eval(env,tail_position);
    }
};

class SetNode final:public AST::ASTNodeBase{
    int depth;
    int index;
    AST::ASTNode value;

public:
    SetNode(int depth,int index,AST::ASTNode value)
    :depth(depth),index(index),value(std::move(value))
    {
    }

    Evaluator::EvalResult eval(Frame::Env& env,bool) const override
    {
        auto result=Evaluator::evaluate(*value,env,false);
        env.set(depth,index,std::move(result));
        return Datum_Utility::Datum(new Datum_Utility::VoidDatum());
    }
};

class LambdaNode final : public AST::ASTNodeBase{
    std::vector<std::string> parameters;
    std::optional<std::string> rest_parameter;
    std::vector<AST::ASTNode> body;
    public:
    LambdaNode(std::vector<std::string> parameters,
               std::optional<std::string> rest_parameter,
               std::vector<AST::ASTNode> body)
        : parameters(std::move(parameters)),
          rest_parameter(std::move(rest_parameter)),
          body(std::move(body)) {}

    Evaluator::EvalResult eval(Frame::Env& env, bool) const override
    {
        return Datum_Utility::Datum(new Evaluator::ClosureProcedure(
            parameters, rest_parameter, body, env.shared_from_this()));
    }
};

class VariableNode final:public AST::ASTNodeBase
{
    int depth;
    int index;
    public:
    VariableNode(int depth,int index)
    :depth(depth),index(index)
    {
    }
    
    Evaluator::EvalResult eval(Frame::Env& env,bool) const override
    {
        return env.get(depth,index);
    }

};

class DefineNode final:public AST::ASTNodeBase
{
    AST::ASTNode value;
    public:
    explicit DefineNode(AST::ASTNode value):value(std::move(value))
    {
    }

    Evaluator::EvalResult eval(Frame::Env& env,bool)const override
    {
        auto result=Evaluator::evaluate(*value,env,false);
        env.add(std::move(result));
        return Datum_Utility::Datum(new Datum_Utility::VoidDatum());
    }
};

class CallNode final:public AST::ASTNodeBase
{
     AST::ASTNode callee;
     std::vector<AST::ASTNode> operands;

     public:
     CallNode(AST::ASTNode callee,std::vector<AST::ASTNode> operands)
     :callee(std::move(callee)),operands(std::move(operands)){}

     Evaluator::EvalResult eval(Frame::Env& env,bool)const override
     {
        auto procedure=Evaluator::evaluate(*callee,env,false);
        std::vector<Datum_Utility::Datum> arguments;
        arguments.reserve(operands.size());

        for(const auto& operand:operands)
        arguments.push_back(Evaluator::evaluate(*operand,env,false));

        return Evaluator::apply(procedure,arguments,env);

     }
};

namespace Analyzer {
    static AST::ASTNode analyze_impl(const Datum_Utility::Datum&datum, Frame::CompileEnv& env,bool at_top=false)
    {
        // TODO Analyzer: design the AST and analyze the core language.
        using Datum_Utility::Datum_Type;
        switch(datum.getType())
        {
        case Datum_Type::D_Boolean:
        case Datum_Type::D_Integer:
        case Datum_Type::D_Rational:
        case Datum_Type::D_Character:
        case Datum_Type::D_String:
            return AST::ASTNode(std::make_shared<LiteralNode>(datum));
        case Datum_Type::D_Symbol:
        {
            const auto&name=static_cast<const Datum_Utility::SymbolDatum&>(*datum.base).value;
            const auto [depth,index] =env.resolve(name);

            if(depth<0)
            throw SchemeException::Analyzer_Error("Unbound variable: "+name);

            return AST::ASTNode(std::make_shared<VariableNode>(depth,index));
        }
        case Datum_Type::D_Pair:
        {
            using Datum_Utility::PairDatum;
            using Datum_Utility::SymbolDatum;


            const auto& [head,args]=static_cast<const PairDatum&>(*datum.base).value;

            if(head.getType()==Datum_Type::D_Symbol)
            {
                const auto &name=static_cast<const SymbolDatum&>(*head.base).value;
                if (name=="quote")
                {
                if(args.getType()!=Datum_Type::D_Pair)
                throw SchemeException::Analyzer_Error("quote expects one argument");
                const auto& [value,rest]=static_cast<const PairDatum&>(*args.base).value;
                if(rest.getType()!=Datum_Type::D_NIL)
                throw SchemeException::Analyzer_Error("quote expects one argument");

                return AST::ASTNode(std::make_shared<LiteralNode>(value));
                }

                if(name=="if")
                {
                    std::vector<Datum_Utility::Datum> parts;
                    const Datum_Utility::Datum* current=&args;

                    while(current->getType()==Datum_Type::D_Pair)
                    {
                     const auto& [part,rest]=static_cast<const PairDatum&>(*current->base).value;
                     parts.push_back(part);
                     current=&rest;
                    }

                    if(current->getType()!=Datum_Type::D_NIL||parts.size()<2||parts.size()>3)
                    throw SchemeException::Analyzer_Error("if expects two or three arguments");
                    auto condition=analyze_impl(parts[0],env);
                    auto then_branch=analyze_impl(parts[1],env);
                    std::optional<AST::ASTNode> else_branch;
                    if(parts.size()==3)
                    else_branch=analyze_impl(parts[2],env);
                    return AST::ASTNode(std::make_shared<IfNode>(std::move(condition),std::move(then_branch),std::move(else_branch)));
                }

                if(name=="define")
                {
                    if(!at_top||!env.is_global())
                    throw SchemeException::Analyzer_Error("define is only allowed at top level");
                    if(args.getType()!=Datum_Type::D_Pair)
                    throw SchemeException::Analyzer_Error("define expects a name and a value");
                    const auto&[target,rest]=static_cast<const PairDatum&>(*args.base).value;
                    if (target.getType() != Datum_Type::D_Symbol ||rest.getType() != Datum_Type::D_Pair)
                    throw SchemeException::Analyzer_Error("define expects a name and a value");
                    const auto& [value, end] =static_cast<const PairDatum&>(*rest.base).value;
                    if (end.getType() != Datum_Type::D_NIL)
                    throw SchemeException::Analyzer_Error("define expects a name and a value");
                    const auto& target_name =static_cast<const SymbolDatum&>(*target.base).value;
                    if (env.resolve(target_name).first >= 0)
                    throw SchemeException::Analyzer_Error("Duplicate definition: " + target_name);
                    env.add(target_name);
                    try {
                        return AST::ASTNode(
                            std::make_shared<DefineNode>(analyze_impl(value, env)));
                    } catch (...) {
                        env.remove_last();
                        throw;
                    }
                }

                if (name=="set!")
                {
                    if (args.getType() != Datum_Type::D_Pair)
                    throw SchemeException::Analyzer_Error("set! expects a variable and a value");

                    const auto& [target, rest] =static_cast<const PairDatum&>(*args.base).value;
                    if (target.getType() != Datum_Type::D_Symbol ||rest.getType() != Datum_Type::D_Pair)
                    throw SchemeException::Analyzer_Error("set! expects a variable and a value");
                    const auto& [value, end] =static_cast<const PairDatum&>(*rest.base).value;
                    if (end.getType() != Datum_Type::D_NIL)
                    throw SchemeException::Analyzer_Error("set! expects a variable and a value");
                    const auto& target_name =static_cast<const SymbolDatum&>(*target.base).value;
                    const auto [depth, index] = env.resolve(target_name);
                    if (depth < 0)
                    throw SchemeException::Analyzer_Error("Unbound variable: " + target_name);
                    return AST::ASTNode(
                        std::make_shared<SetNode>(depth, index, analyze_impl(value, env)));
                }
                
                if(name=="begin")
                {
                    std::vector<Datum_Utility::Datum> parts;
                    const Datum_Utility::Datum* current=&args;

                    while(current->getType()==Datum_Type::D_Pair)
                    {
                        const auto& [part,rest]=static_cast<const PairDatum&>(*current->base).value;
                        parts.push_back(part);
                        current=&rest;
                    }
                
                    if(current->getType()!=Datum_Type::D_NIL||parts.empty())
                    throw SchemeException::Analyzer_Error("begin expects at least one expression");
                    std::vector<AST::ASTNode> body;
                    body.reserve(parts.size());
                    
                    for(const auto& part:parts)
                    {
                        body.push_back(analyze_impl(part,env));
                    }

                    return AST::ASTNode(std::make_shared<BeginNode>(std::move(body)));
                }
                if(name=="lambda")
                {
                if (args.getType() != Datum_Type::D_Pair)
                throw SchemeException::Analyzer_Error("lambda expects parameters and a body");
                const auto& [formals, expressions] =static_cast<const PairDatum&>(*args.base).value;
                Frame::CompileEnv local_env(&env, {});
                std::vector<std::string> parameters;
                std::optional<std::string> rest_parameter;
                const auto register_parameter = [&](const Datum_Utility::Datum& parameter)
                {
                if(parameter.getType() != Datum_Type::D_Symbol)
                throw SchemeException::Analyzer_Error("lambda parameter must be a symbol");
                const auto& parameter_name=static_cast<const SymbolDatum&>(*parameter.base).value;
                if (local_env.resolve(parameter_name).first==0)
                throw SchemeException::Analyzer_Error("Duplicate parameter: " + parameter_name);
                local_env.add(parameter_name);
                return parameter_name;
                };
                const auto* current = &formals;
                while (current->getType() == Datum_Type::D_Pair) {
                const auto& [parameter, rest] =
                static_cast<const PairDatum&>(*current->base).value;
                parameters.push_back(register_parameter(parameter));
                current=&rest;
                }
                if (current->getType() != Datum_Type::D_NIL)
                rest_parameter = register_parameter(*current);
                std::vector<AST::ASTNode> body;
                current = &expressions;
                while (current->getType() == Datum_Type::D_Pair) {
                const auto& [expression, rest]=static_cast<const PairDatum&>(*current->base).value;
                body.push_back(analyze_impl(expression, local_env));
                current = &rest;
                }
                if (current->getType() != Datum_Type::D_NIL || body.empty())
                throw SchemeException::Analyzer_Error("lambda expects a nonempty body");
                return AST::ASTNode(std::make_shared<LambdaNode>(std::move(parameters), std::move(rest_parameter), std::move(body)));
                }



            }
        auto callee=analyze_impl(head,env);
        std::vector<AST::ASTNode> operands;
        const auto* current=&args;

        while(current->getType()==Datum_Type::D_Pair)
        {
            const auto& [operand,rest]=static_cast<const PairDatum&>(*current->base).value;
            operands.push_back(analyze_impl(operand,env));
            current=&rest;
        }
        if(current->getType()!=Datum_Type::D_NIL)
        throw SchemeException::Analyzer_Error("Call expects a proper list");

        return AST::ASTNode(std::make_shared<CallNode>(std::move(callee),std::move(operands)));

            
        }
        default:
            throw SchemeException::Analyzer_Error("Unsupported expression");
        }
    }
    
    
    AST::ASTNode analyze(const Datum_Utility::Datum& datum, Frame::CompileEnv& env)
{
    return analyze_impl(datum, env, true);
}
}
