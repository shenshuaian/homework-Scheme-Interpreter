#include "Frame.h"

#include <algorithm>
#include <stdexcept>
#include <utility>
namespace Frame {
    namespace {
        int depth_to_root(const CompileEnv* environment)
        {
            int depth = 0;
            while (environment->parent) {
                environment = environment->parent;
                ++depth;
            }
            return depth;
        }
    }

    CompileEnv::CompileEnv() : parent(nullptr) {}

    CompileEnv::CompileEnv(CompileEnv* parent, const std::vector<std::string>& local)
        : parent(parent), local_vars(local) {}

    std::pair<int, int> CompileEnv::resolve(const std::string& name) const
    {
        int depth = 0;
        const CompileEnv* environment = this;
        while (environment) {
            const auto found = std::find(environment->local_vars.begin(),
                                         environment->local_vars.end(), name);
            if (found != environment->local_vars.end())
                return {depth, static_cast<int>(found - environment->local_vars.begin())};
            environment = environment->parent;
            ++depth;
        }

        const int root_depth = depth_to_root(this);
        const CompileEnv* root = this;
        while (root->parent) root = root->parent;
        const auto alias = root->introduced_aliases.find(name);
        if (alias != root->introduced_aliases.end()) {
            const auto found = std::find(root->local_vars.begin(), root->local_vars.end(),
                                         alias->second);
            if (found != root->local_vars.end())
                return {root_depth, static_cast<int>(found - root->local_vars.begin())};
        }
        return {-1, -1};
    }

    std::pair<int, int> CompileEnv::add(const std::string& name)
    {
        const int index = static_cast<int>(local_vars.size());
        local_vars.push_back(name);
        return {0, index};
    }

    void CompileEnv::remove_last()
    {
        if (local_vars.empty())
            throw std::logic_error("Cannot remove an empty compile-time frame");
        local_vars.pop_back();
    }

    bool CompileEnv::is_global() const
    {
        return parent == nullptr;
    }

    void CompileEnv::add_alias(const std::string& introduced, const std::string& original)
    {
        CompileEnv* root = this;
        while (root->parent) root = root->parent;
        root->introduced_aliases.insert_or_assign(introduced, original);
    }

    Env::Env(std::shared_ptr<Env> parent)
    {
        // TODO Evaluation: initialize a runtime frame and its enclosing environment.
        parent=std::move(parent);
    }

    Datum_Utility::Datum Env::get(int depth, int index) const
    {
        // TODO Evaluation: retrieve the binding at the lexical address.
        if(depth==0)
        return values.at(index);
        if(depth<0||!parent)
        throw std::out_of_range("Invalid environment depth");
        else
        return parent->get(depth-1,index);
    }

    void Env::set(int depth, int index, Datum_Utility::Datum datum)
    {
        // TODO Evaluation: update the binding at the lexical address.
        if(depth==0)
        {values[index]=std::move(datum);
        return;
        }
        if(depth<0||!parent)
        throw std::out_of_range("Invalid environment depth");
        else
        parent->set(depth-1,index,std::move(datum));
    }

    void Env::add(Datum_Utility::Datum datum)
    {
        // TODO Evaluation: add a binding in the current frame.
        values.push_back(std::move(datum));  
    }
}
