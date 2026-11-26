#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace std;
struct Error : runtime_error { Error() : runtime_error("RuntimeError") {} };
struct Exit {};
void require(bool condition) { if (!condition) throw Error(); }
struct Syntax {
    enum Kind { ATOM, STRING, LIST } kind = ATOM;
    string text;
    vector<shared_ptr<Syntax>> items;
};
using S = shared_ptr<Syntax>;
void space() {
    for (;;) {
        while (isspace(cin.peek())) cin.get();
        if (cin.peek() != ';') return;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
}
S readSyntax() {
    space(); require(cin.peek() != EOF);
    auto s = make_shared<Syntax>();
    int c = cin.get();
    if (c == '(' || c == '[') {
        s->kind = Syntax::LIST;
        for (;;) {
            space(); require(cin.peek() != EOF);
            if (cin.peek() == ')' || cin.peek() == ']') {
                int end = cin.get(); require(end == (c == '(' ? ')' : ']')); break;
            }
            s->items.push_back(readSyntax());
        }
    } else if (c == '\'') {
        s->kind = Syntax::LIST;
        auto q = make_shared<Syntax>(); q->text = "quote";
        s->items = {q, readSyntax()};
    } else if (c == '"') {
        s->kind = Syntax::STRING;
        while (cin.peek() != '"') {
            require(cin.peek() != EOF);
            char ch = cin.get();
            if (ch == '\\') {
                require(cin.peek() != EOF); ch = cin.get();
                if (ch == 'n') ch = '\n';
                else if (ch == 't') ch = '\t';
                else if (ch == 'r') ch = '\r';
            }
            s->text += ch;
        }
        cin.get();
    } else {
        require(c != ')' && c != ']'); s->text += char(c);
        while (cin.peek() != EOF && !isspace(cin.peek()) &&
               string("()[];\"'").find(char(cin.peek())) == string::npos)
            s->text += char(cin.get());
    }
    return s;
}
struct Env;
using E = shared_ptr<Env>;
struct Value;
using V = shared_ptr<Value>;
struct Value {
    enum Type { INT, RAT, BOOL, STR, SYM, NIL, PAIR, PROC, VOID } type;
    long long n = 0, d = 1;
    string text;
    V car, cdr;
    vector<string> params;
    vector<S> body;
    E env;
    bool explicitVoid = false;
    explicit Value(Type t) : type(t) {}
};
struct Env {
    unordered_map<string, V> vars;
    E parent;
    explicit Env(E p = nullptr) : parent(p) {}
    V* lookup(const string& key) {
        for (Env* e = this; e; e = e->parent.get()) {
            auto it = e->vars.find(key);
            if (it != e->vars.end()) return &it->second;
        }
        return nullptr;
    }
};
V value(Value::Type t) { return make_shared<Value>(t); }
V boolean(bool b) { auto v = value(Value::BOOL); v->n = b; return v; }
V number(long long n, long long d = 1, bool rational = false) {
    require(d != 0);
    auto g = gcd(n, d); n /= g; d /= g;
    if (d < 0) { n = -n; d = -d; }
    auto v = value(rational || d != 1 ? Value::RAT : Value::INT);
    v->n = n; v->d = d; return v;
}
V textValue(Value::Type t, const string& s) { auto v = value(t); v->text = s; return v; }
V pairValue(V a, V b) { auto v = value(Value::PAIR); v->car = a; v->cdr = b; return v; }
bool truth(V v) { return v->type != Value::BOOL || v->n; }
bool numeric(V v) { return v->type == Value::INT || v->type == Value::RAT; }
long long int32(long long n) { return static_cast<int32_t>(static_cast<uint32_t>(n)); }
bool integerToken(const string& s) {
    size_t i = (!s.empty() && (s[0] == '+' || s[0] == '-')) ? 1 : 0;
    if (i == s.size()) return false;
    for (; i < s.size(); ++i) if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    return true;
}
V literal(S s) {
    if (s->kind == Syntax::STRING) return textValue(Value::STR, s->text);
    if (s->kind != Syntax::ATOM) return nullptr;
    if (s->text == "#t" || s->text == "#f") return boolean(s->text == "#t");
    if (integerToken(s->text)) return number(int32(stoll(s->text)));
    auto p = s->text.find('/');
    if (p != string::npos && integerToken(s->text.substr(0,p)) && integerToken(s->text.substr(p+1)) && stoll(s->text.substr(p+1)) > 0)
        return number(int32(stoll(s->text.substr(0,p))), int32(stoll(s->text.substr(p+1))), true);
    return nullptr;
}
string identifier(S s) {
    require(s->kind == Syntax::ATOM && !s->text.empty());
    auto& t = s->text;
    require(!isdigit(static_cast<unsigned char>(t[0])) && t[0] != '.' && t[0] != '@');
    require(t.find_first_of("#'\"`") == string::npos && !literal(s));
    return t;
}
V quote(S s) {
    if (auto v = literal(s)) return v;
    if (s->kind == Syntax::ATOM) return textValue(Value::SYM, s->text);
    V tail = value(Value::NIL);
    size_t end = s->items.size();
    for (size_t i = 0; i < end; ++i) {
        if (s->items[i]->kind == Syntax::ATOM && s->items[i]->text == ".") {
            require(i > 0 && i + 2 == end);
            tail = quote(s->items[i+1]); end = i; break;
        }
    }
    while (end) tail = pairValue(quote(s->items[--end]), tail);
    return tail;
}
void show(V v, bool display = false) {
    switch (v->type) {
    case Value::INT: case Value::RAT:
        cout << v->n; if (v->d != 1) cout << '/' << v->d; break;
    case Value::BOOL: cout << (v->n ? "#t" : "#f"); break;
    case Value::STR: if (!display) cout << '"'; cout << v->text; if (!display) cout << '"'; break;
    case Value::SYM: cout << v->text; break;
    case Value::NIL: cout << "()"; break;
    case Value::VOID: cout << "#<void>"; break;
    case Value::PROC: cout << "#<procedure>"; break;
    case Value::PAIR:
        cout << '('; show(v->car);
        for (v = v->cdr; v->type == Value::PAIR; v = v->cdr) { cout << ' '; show(v->car); }
        if (v->type != Value::NIL) { cout << " . "; show(v); }
        cout << ')';
    }
}
const unordered_set<string> primitives = {
    "+", "-", "*", "/", "<", "<=", "=", ">=", ">", "modulo", "expt",
    "cons", "car", "cdr", "list", "list?", "set-car!", "set-cdr!", "not", "eq?",
    "boolean?", "number?", "null?", "pair?", "procedure?", "symbol?", "string?",
    "void", "exit", "display", "and", "or"
};
const unordered_set<string> special = {"quote", "if", "cond", "begin", "lambda", "define", "let", "letrec", "set!"};
V builtin(const string& op, const vector<V>& a) {
    auto arity = [&](size_t n) { require(a.size() == n); };
    if (op == "exit") { arity(0); throw Exit(); }
    if (op == "void") { arity(0); auto v = value(Value::VOID); v->explicitVoid = true; return v; }
    if (op == "list") {
        V v = value(Value::NIL);
        for (auto it = a.rbegin(); it != a.rend(); ++it) v = pairValue(*it, v);
        return v;
    }
    if (op == "+" || op == "-" || op == "*" || op == "/") {
        for (auto v : a) require(numeric(v));
        if (op == "-" || op == "/") require(!a.empty());
        V result = number(op == "*" || op == "/" ? 1 : 0);
        size_t start = 0;
        if ((op == "-" || op == "/") && a.size() > 1) { result = a[0]; start = 1; }
        for (size_t i = start; i < a.size(); ++i) {
            auto b = a[i]; long long n = result->n, d = result->d;
            bool rational = result->type == Value::RAT || b->type == Value::RAT;
            if (op == "+") result = number(int32(n*b->d+b->n*d),int32(d*b->d),rational);
            if (op == "-") result = number(int32(n*b->d-b->n*d),int32(d*b->d),rational);
            if (op == "*") result = number(int32(n*b->n),int32(d*b->d),rational);
            if (op == "/") result = number(int32(n*b->d),int32(d*b->n),true);
        }
        return result;
    }
    if (op == "<" || op == "<=" || op == "=" || op == ">=" || op == ">") {
        require(a.size() >= 2);
        for (auto v : a) require(numeric(v));
        bool ok = true;
        for (size_t i = 1; i < a.size(); ++i) {
            auto x = int32(a[i-1]->n*a[i]->d), y = int32(a[i]->n*a[i-1]->d);
            ok &= op == "<" ? x < y : op == "<=" ? x <= y : op == "=" ? x == y : op == ">=" ? x >= y : x > y;
        }
        return boolean(ok);
    }
    if (op == "modulo" || op == "expt") {
        arity(2); require(a[0]->type == Value::INT && a[1]->type == Value::INT);
        long long x = a[0]->n, y = a[1]->n;
        if (op == "modulo") { require(y != 0); return number(x % y); }
        require(y >= 0 && (x != 0 || y != 0));
        long long r = 1;
        while (y) {
            if (y & 1) { r *= x; require(r >= INT_MIN && r <= INT_MAX); }
            y >>= 1;
            if (y) { x *= x; require(x >= INT_MIN && x <= INT_MAX); }
        }
        return number(r);
    }
    if (op == "cons") { arity(2); return pairValue(a[0], a[1]); }
    if (op == "set-car!" || op == "set-cdr!") {
        arity(2); require(a[0]->type == Value::PAIR);
        (op == "set-car!" ? a[0]->car : a[0]->cdr) = a[1]; return value(Value::VOID);
    }
    if (op == "eq?") {
        arity(2); auto x = a[0], y = a[1]; bool equal = x == y;
        if (x->type == y->type) {
            if (x->type == Value::INT || x->type == Value::BOOL) equal = x->n == y->n;
            if (x->type == Value::SYM) equal = x->text == y->text;
            if (x->type == Value::NIL || x->type == Value::VOID) equal = true;
        }
        return boolean(equal);
    }
    if (op == "and" || op == "or") {
        V r = boolean(op == "and");
        for (auto v : a) { r = v; if (truth(v) == (op == "or")) break; }
        return r;
    }
    arity(1); auto v = a[0];
    if (op == "car" || op == "cdr") { require(v->type == Value::PAIR); return op == "car" ? v->car : v->cdr; }
    if (op == "display") { show(v, true); return value(Value::VOID); }
    if (op == "not") return boolean(!truth(v));
    if (op == "list?") {
        unordered_set<Value*> seen;
        while (v->type == Value::PAIR) { if (!seen.insert(v.get()).second) return boolean(false); v = v->cdr; }
        return boolean(v->type == Value::NIL);
    }
    const unordered_map<string, Value::Type> predicates = {
        {"boolean?",Value::BOOL}, {"number?",Value::INT}, {"null?",Value::NIL},
        {"pair?",Value::PAIR}, {"procedure?",Value::PROC}, {"symbol?",Value::SYM}, {"string?",Value::STR}
    };
    auto it = predicates.find(op); require(it != predicates.end());
    return boolean(v->type == it->second);
}
V eval(S s, E env);
V sequence(const vector<S>& body, size_t start, E env) {
    V result = value(Value::VOID);
    for (; start < body.size(); ++start) result = eval(body[start], env);
    return result;
}
V closure(S params, const vector<S>& body, size_t start, E env) {
    require(params->kind == Syntax::LIST && start < body.size());
    auto v = value(Value::PROC); v->env = env;
    unordered_set<string> names;
    for (auto p : params->items) {
        string name = identifier(p); require(names.insert(name).second); v->params.push_back(name);
    }
    v->body.assign(body.begin()+start, body.end()); return v;
}
V eval(S s, E env) {
    // Tail calls replace the expression and environment instead of growing the stack.
    for (;;) {
        if (auto v = literal(s)) return v;
        if (s->kind == Syntax::ATOM) {
            string name = identifier(s);
            if (auto slot = env->lookup(name)) { require(bool(*slot)); return *slot; }
            require(primitives.count(name)); return textValue(Value::PROC, name);
        }
        auto& a = s->items;
        if (a.empty()) return value(Value::NIL);
        string op = a[0]->kind == Syntax::ATOM ? a[0]->text : "";
        bool shadowed = env->lookup(op);
        if (!shadowed) {
            if (op == "quote") { require(a.size() == 2); return quote(a[1]); }
            if (op == "if") {
                require(a.size() == 4); s = truth(eval(a[1],env)) ? a[2] : a[3]; continue;
            }
            if (op == "begin") {
                if (a.size() == 1) return value(Value::VOID);
                for (size_t i = 1; i+1 < a.size(); ++i) eval(a[i],env);
                s = a.back(); continue;
            }
            if (op == "and" || op == "or") {
                V result = boolean(op == "and");
                for (size_t i = 1; i < a.size(); ++i) {
                    result = eval(a[i],env); if (truth(result) == (op == "or")) return result;
                }
                return result;
            }
            if (op == "cond") {
                for (size_t i = 1; i < a.size(); ++i)
                    require(a[i]->kind == Syntax::LIST && !a[i]->items.empty());
                S next;
                for (size_t i = 1; i < a.size(); ++i) {
                    require(a[i]->kind == Syntax::LIST && !a[i]->items.empty());
                    auto& clause = a[i]->items;
                    V condition = clause[0]->kind == Syntax::ATOM && clause[0]->text == "else" ? boolean(true) : eval(clause[0],env);
                    if (!truth(condition)) continue;
                    if (clause.size() == 1) return condition;
                    for (size_t j = 1; j+1 < clause.size(); ++j) eval(clause[j],env);
                    next = clause.back(); break;
                }
                if (!next) {
                    auto result = value(Value::VOID);
                    result->explicitVoid = true;
                    return result;
                }
                s = next; continue;
            }
            if (op == "lambda") { require(a.size() >= 3); return closure(a[1], a, 2, env); }
            if (op == "define") {
                require(a.size() >= 3);
                string name; V v;
                if (a[1]->kind == Syntax::LIST) {
                    require(!a[1]->items.empty()); name = identifier(a[1]->items[0]);
                    auto params = make_shared<Syntax>(*a[1]); params->items.erase(params->items.begin());
                    v = closure(params,a,2,env);
                } else name = identifier(a[1]);
                require(!primitives.count(name) && !special.count(name));
                if (!v) v = sequence(a,2,env);
                env->vars[name] = v; return value(Value::VOID);
            }
            if (op == "set!") {
                require(a.size() == 3); string name = identifier(a[1]);
                auto slot = env->lookup(name); require(slot && *slot);
                V v = eval(a[2], env);
                // Evaluation can insert bindings and rehash the environment map.
                *env->lookup(name) = v; return value(Value::VOID);
            }
            if (op == "let" || op == "letrec") {
                require(a.size() >= 3 && a[1]->kind == Syntax::LIST);
                auto local = make_shared<Env>(env);
                vector<string> names; vector<S> expressions; vector<V> values;
                for (auto binding : a[1]->items) {
                    require(binding->kind == Syntax::LIST && binding->items.size() == 2);
                    string name = identifier(binding->items[0]);
                    require(!local->vars.count(name)); local->vars[name] = nullptr;
                    names.push_back(name); expressions.push_back(binding->items[1]);
                }
                for (auto expr : expressions) values.push_back(eval(expr, op == "letrec" ? local : env));
                for (size_t i = 0; i < names.size(); ++i) local->vars[names[i]] = values[i];
                for (size_t i = 2; i+1 < a.size(); ++i) eval(a[i],local);
                s = a.back(); env = local; continue;
            }
        }
        auto proc = eval(a[0],env); require(proc->type == Value::PROC);
        vector<V> args;
        for (size_t i = 1; i < a.size(); ++i) args.push_back(eval(a[i],env));
        if (!proc->text.empty()) return builtin(proc->text,args);
        require(args.size() == proc->params.size());
        auto local = make_shared<Env>(proc->env);
        for (size_t i = 0; i < args.size(); ++i) local->vars[proc->params[i]] = args[i];
        for (size_t i = 0; i+1 < proc->body.size(); ++i) eval(proc->body[i],local);
        s = proc->body.back(); env = local;
    }
}
int main() {
    ios::sync_with_stdio(false); cin.tie(nullptr);
    auto env = make_shared<Env>();
    for (;;) {
        space(); if (cin.peek() == EOF) break;
        try {
            auto result = eval(readSyntax(),env);
            if (result->type != Value::VOID || result->explicitVoid) { show(result); cout << '\n'; }
        } catch (const Exit&) { break; }
        catch (const exception&) { cout << "RuntimeError\n"; }
    }
}
