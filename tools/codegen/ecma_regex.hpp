#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>
#include <vector>

// A matcher of the ECMA-262 regular expressions with the u flag and no other flag. The generator uses it only
// to tell whether a default value matches a pattern. It answers unknown for a syntax error, for the syntax that
// it does not handle (lookaround, named groups, backreferences, \p, modifiers), and above its limits.
namespace cpp_yyjson_codegen::detail::ecma
{
    enum class result
    {
        match,
        no_match,
        unknown
    };

    struct limits
    {
        std::size_t states = 10000;  // the states of the automaton, without the accepting state
        std::size_t depth = 100;     // the nested groups
        std::size_t work = 1000000;  // the states that the search visits and the ranges that it compares
    };

    namespace impl
    {
        struct give_up
        {
        };

        struct range
        {
            char32_t lo;
            char32_t hi;
        };
        using char_set = std::vector<range>;

        inline constexpr char32_t max_code_point = 0x10FFFF;

        inline char_set normalize(char_set set)
        {
            std::ranges::sort(set, {}, &range::lo);
            char_set merged;
            for (const auto& r : set)
            {
                if (!merged.empty() && r.lo <= merged.back().hi + 1)
                    merged.back().hi = std::max(merged.back().hi, r.hi);
                else
                    merged.push_back(r);
            }
            return merged;
        }

        inline char_set complement(const char_set& set)
        {
            char_set out;
            char32_t next = 0;
            for (const auto& r : set)
            {
                if (r.lo > next) out.push_back({next, r.lo - 1});
                next = r.hi + 1;
            }
            if (next <= max_code_point) out.push_back({next, max_code_point});
            return out;
        }

        inline bool contains(const char_set& set, char32_t c)
        {
            return std::ranges::any_of(set, [c](const range& r) { return r.lo <= c && c <= r.hi; });
        }

        inline char_set digit_set() { return {{U'0', U'9'}}; }
        inline char_set word_set() { return {{U'0', U'9'}, {U'A', U'Z'}, {U'_', U'_'}, {U'a', U'z'}}; }
        inline char_set line_terminator_set() { return {{0x0A, 0x0A}, {0x0D, 0x0D}, {0x2028, 0x2029}}; }

        // WhiteSpace and LineTerminator of ECMA-262: U+FEFF and the category Zs, without U+0085 and U+180E
        inline char_set space_set()
        {
            return normalize({{0x09, 0x0D},
                              {0x20, 0x20},
                              {0xA0, 0xA0},
                              {0x1680, 0x1680},
                              {0x2000, 0x200A},
                              {0x2028, 0x2029},
                              {0x202F, 0x202F},
                              {0x205F, 0x205F},
                              {0x3000, 0x3000},
                              {0xFEFF, 0xFEFF}});
        }

        inline bool is_word(char32_t c)
        {
            return (c >= U'0' && c <= U'9') || (c >= U'A' && c <= U'Z') || c == U'_' || (c >= U'a' && c <= U'z');
        }

        inline std::vector<char32_t> decode(std::string_view text)
        {
            std::vector<char32_t> out;
            for (std::size_t i = 0; i < text.size();)
            {
                const auto lead = static_cast<unsigned char>(text[i]);
                if (lead < 0x80)
                {
                    out.push_back(lead);
                    ++i;
                    continue;
                }
                std::size_t tail = 0;
                if ((lead & 0xE0) == 0xC0)
                    tail = 1;
                else if ((lead & 0xF0) == 0xE0)
                    tail = 2;
                else if ((lead & 0xF8) == 0xF0)
                    tail = 3;
                else
                    throw give_up{};
                constexpr char32_t least[] = {0, 0x80, 0x800, 0x10000};
                char32_t c = lead & (0x3Fu >> tail);
                if (text.size() - i <= tail) throw give_up{};
                for (std::size_t k = 1; k <= tail; ++k)
                {
                    const auto byte = static_cast<unsigned char>(text[i + k]);
                    if ((byte & 0xC0) != 0x80) throw give_up{};
                    c = (c << 6) | (byte & 0x3Fu);
                }
                if (c < least[tail] || c > max_code_point || (c >= 0xD800 && c <= 0xDFFF)) throw give_up{};
                out.push_back(c);
                i += tail + 1;
            }
            return out;
        }

        enum class kind
        {
            chars,
            begin,
            end,
            word,
            not_word,
            concat,
            alt,
            repeat
        };

        struct node
        {
            kind k;
            char_set chars = {};
            std::vector<std::size_t> items = {};  // the operands of concat and alt, the body of repeat
            std::uint64_t min = 0;
            std::uint64_t max = 0;
            bool unbounded = false;
            std::size_t size = 0;  // the states that compile gives, saturated at limits::states + 1
        };

        class parser
        {
        public:
            parser(const std::vector<char32_t>& pattern, const limits& lim)
                : p_(pattern), cap_(state_limit(lim) + 1), depth_limit_(lim.depth)
            {
            }

            // the search keeps the accepting state and marks an unvisited state with the largest value, so the
            // limit stays two below it and cap_ never wraps
            static std::size_t state_limit(const limits& lim)
            {
                return std::min(lim.states, std::numeric_limits<std::size_t>::max() - 2);
            }

            std::size_t parse()
            {
                const auto root = disjunction(0);
                if (pos_ != p_.size()) throw give_up{};
                return root;
            }

            std::vector<node> nodes;

        private:
            const std::vector<char32_t>& p_;
            std::size_t pos_ = 0;
            std::size_t cap_;
            std::size_t depth_limit_;

            [[nodiscard]] bool at(char32_t c, std::size_t ahead = 0) const
            {
                return pos_ + ahead < p_.size() && p_[pos_ + ahead] == c;
            }
            [[nodiscard]] bool eof() const { return pos_ == p_.size(); }
            char32_t take()
            {
                if (eof()) throw give_up{};
                return p_[pos_++];
            }
            void expect(char32_t c)
            {
                if (!at(c)) throw give_up{};
                ++pos_;
            }

            [[nodiscard]] std::size_t add(std::size_t a, std::size_t b) const
            {
                return a >= cap_ - std::min(b, cap_) ? cap_ : a + b;
            }
            [[nodiscard]] std::size_t times(std::size_t a, std::uint64_t n) const
            {
                if (a == 0 || n == 0) return 0;
                if (n > (cap_ - 1) / a) return cap_;
                return std::min(cap_, a * static_cast<std::size_t>(n));
            }

            std::size_t push(node n)
            {
                nodes.push_back(std::move(n));
                return nodes.size() - 1;
            }
            std::size_t push_chars(char_set set)
            {
                return push({.k = kind::chars, .chars = normalize(std::move(set)), .size = 1});
            }

            std::size_t disjunction(std::size_t depth)
            {
                std::vector<std::size_t> alts{alternative(depth)};
                while (at(U'|'))
                {
                    ++pos_;
                    alts.push_back(alternative(depth));
                }
                if (alts.size() == 1) return alts.front();
                auto size = alts.size() - 1;
                for (const auto a : alts) size = add(size, nodes[a].size);
                return push({.k = kind::alt, .items = std::move(alts), .size = std::min(size, cap_)});
            }

            std::size_t alternative(std::size_t depth)
            {
                std::vector<std::size_t> items;
                while (!eof() && !at(U'|') && !at(U')')) items.push_back(term(depth));
                if (items.size() == 1) return items.front();
                std::size_t size = 0;
                for (const auto i : items) size = add(size, nodes[i].size);
                return push({.k = kind::concat, .items = std::move(items), .size = size});
            }

            std::size_t term(std::size_t depth)
            {
                if (at(U'^')) return assertion(1, kind::begin);
                if (at(U'$')) return assertion(1, kind::end);
                if (at(U'\\') && at(U'b', 1)) return assertion(2, kind::word);
                if (at(U'\\') && at(U'B', 1)) return assertion(2, kind::not_word);
                return quantifier(atom(depth));
            }

            std::size_t assertion(std::size_t length, kind k)
            {
                pos_ += length;
                if (at(U'*') || at(U'+') || at(U'?') || at(U'{')) throw give_up{};
                return push({.k = k, .size = 1});
            }

            std::size_t atom(std::size_t depth)
            {
                const auto c = take();
                switch (c)
                {
                    case U'.':
                        return push_chars(complement(line_terminator_set()));
                    case U'[':
                        return push_chars(bracket());
                    case U'\\':
                        return push_chars(atom_escape());
                    case U'(':
                        return group(depth);
                    case U')':
                    case U'*':
                    case U'+':
                    case U'?':
                    case U'{':
                    case U'}':
                    case U']':
                    case U'|':
                        throw give_up{};
                    default:
                        return push_chars({{c, c}});
                }
            }

            // lookaround, named groups, and modifiers are not handled, and "(?" before another character is a
            // syntax error
            std::size_t group(std::size_t depth)
            {
                if (depth + 1 > depth_limit_) throw give_up{};
                if (at(U'?'))
                {
                    if (!at(U':', 1)) throw give_up{};
                    pos_ += 2;
                }
                const auto inner = disjunction(depth + 1);
                expect(U')');
                return inner;
            }

            std::uint64_t digits(bool& saturated)
            {
                if (eof() || p_[pos_] < U'0' || p_[pos_] > U'9') throw give_up{};
                constexpr auto top = std::numeric_limits<std::uint64_t>::max();
                std::uint64_t value = 0;
                while (!eof() && p_[pos_] >= U'0' && p_[pos_] <= U'9')
                {
                    const auto d = static_cast<std::uint64_t>(p_[pos_++] - U'0');
                    if (value > (top - d) / 10)
                        saturated = true;
                    else
                        value = value * 10 + d;
                }
                return saturated ? top : value;
            }

            std::size_t quantifier(std::size_t body)
            {
                std::uint64_t min = 0;
                std::uint64_t max = 0;
                bool unbounded = false;
                if (at(U'*'))
                    ++pos_, unbounded = true;
                else if (at(U'+'))
                    ++pos_, min = 1, unbounded = true;
                else if (at(U'?'))
                    ++pos_, max = 1;
                else if (at(U'{'))
                {
                    ++pos_;
                    bool min_saturated = false;
                    bool max_saturated = false;
                    min = max = digits(min_saturated);
                    if (at(U','))
                    {
                        ++pos_;
                        if (at(U'}'))
                            unbounded = true;
                        else
                            max = digits(max_saturated);
                        // a lower count above 64 bits is either above the upper one, which is a syntax error, or
                        // of an order that is not known
                        if (min_saturated && !unbounded) throw give_up{};
                    }
                    expect(U'}');
                    if (!unbounded && min > max) throw give_up{};
                }
                else
                    return body;
                if (at(U'?')) ++pos_;

                const auto c = nodes[body].size;
                std::size_t size = 0;
                if (c != 0) size = add(times(c, min), unbounded ? add(c, 1) : times(add(c, 1), max - min));
                return push(
                    {.k = kind::repeat, .items = {body}, .min = min, .max = max, .unbounded = unbounded, .size = size});
            }

            static int hex(char32_t c)
            {
                if (c >= U'0' && c <= U'9') return static_cast<int>(c - U'0');
                if (c >= U'a' && c <= U'f') return static_cast<int>(c - U'a' + 10);
                if (c >= U'A' && c <= U'F') return static_cast<int>(c - U'A' + 10);
                throw give_up{};
            }

            char32_t hex4()
            {
                char32_t v = 0;
                for (int i = 0; i < 4; ++i) v = v * 16 + static_cast<char32_t>(hex(take()));
                return v;
            }

            // \uHHHH\uHHHH joins a lead and a trail surrogate into one code point, and \u{...} never joins
            char32_t unicode_escape()
            {
                if (at(U'{'))
                {
                    ++pos_;
                    char32_t v = 0;
                    std::size_t count = 0;
                    while (!at(U'}'))
                    {
                        v = v * 16 + static_cast<char32_t>(hex(take()));
                        if (v > max_code_point) throw give_up{};
                        ++count;
                    }
                    ++pos_;
                    if (count == 0) throw give_up{};
                    return v;
                }
                const auto lead = hex4();
                if (lead < 0xD800 || lead > 0xDBFF || !at(U'\\') || !at(U'u', 1)) return lead;
                const auto saved = pos_;
                pos_ += 2;
                char32_t trail = 0;
                for (int i = 0; i < 4; ++i)
                {
                    if (eof()) break;
                    const auto c = p_[pos_];
                    const bool is_hex =
                        (c >= U'0' && c <= U'9') || (c >= U'a' && c <= U'f') || (c >= U'A' && c <= U'F');
                    if (!is_hex) break;
                    trail = trail * 16 + static_cast<char32_t>(hex(c));
                    ++pos_;
                    if (i == 3 && trail >= 0xDC00 && trail <= 0xDFFF)
                        return 0x10000 + ((lead - 0xD800) << 10) + (trail - 0xDC00);
                }
                pos_ = saved;
                return lead;
            }

            // CharacterEscape of the u mode, after the backslash and the character c
            char32_t character_escape(char32_t c)
            {
                switch (c)
                {
                    case U't':
                        return 0x09;
                    case U'n':
                        return 0x0A;
                    case U'v':
                        return 0x0B;
                    case U'f':
                        return 0x0C;
                    case U'r':
                        return 0x0D;
                    case U'c':
                    {
                        const auto x = take();
                        if ((x >= U'a' && x <= U'z') || (x >= U'A' && x <= U'Z')) return x % 32;
                        throw give_up{};
                    }
                    case U'0':
                        if (!eof() && p_[pos_] >= U'0' && p_[pos_] <= U'9') throw give_up{};
                        return 0;
                    case U'x':
                    {
                        const auto hi = hex(take());
                        return static_cast<char32_t>(hi * 16 + hex(take()));
                    }
                    case U'u':
                        return unicode_escape();
                    case U'^':
                    case U'$':
                    case U'\\':
                    case U'.':
                    case U'*':
                    case U'+':
                    case U'?':
                    case U'(':
                    case U')':
                    case U'[':
                    case U']':
                    case U'{':
                    case U'}':
                    case U'|':
                    case U'/':
                        return c;
                    default:
                        throw give_up{};
                }
            }

            // gives the set of \d, \D, \w, \W, \s, or \S, and false for any other escape
            static bool class_escape(char32_t c, char_set& set)
            {
                switch (c)
                {
                    case U'd':
                        set = digit_set();
                        return true;
                    case U'D':
                        set = complement(digit_set());
                        return true;
                    case U'w':
                        set = word_set();
                        return true;
                    case U'W':
                        set = complement(word_set());
                        return true;
                    case U's':
                        set = space_set();
                        return true;
                    case U'S':
                        set = complement(space_set());
                        return true;
                    default:
                        return false;
                }
            }

            char_set atom_escape()
            {
                const auto c = take();
                if (char_set set; class_escape(c, set)) return set;
                // \p, \P, \k, and the backreferences are not handled, and \b and \B are assertions
                if (c == U'p' || c == U'P' || c == U'k' || (c >= U'1' && c <= U'9') || c == U'b' || c == U'B')
                    throw give_up{};
                const auto v = character_escape(c);
                return {{v, v}};
            }

            struct class_atom
            {
                char_set set;
                bool single;
                char32_t value;
            };

            class_atom bracket_atom()
            {
                const auto c = take();
                if (c != U'\\') return {{{c, c}}, true, c};
                const auto e = take();
                if (char_set set; class_escape(e, set)) return {std::move(set), false, 0};
                if (e == U'p' || e == U'P' || e == U'B' || e == U'k' || (e >= U'1' && e <= U'9')) throw give_up{};
                char32_t v = 0;
                if (e == U'b')
                    v = 0x08;
                else if (e == U'-')
                    v = U'-';
                else
                    v = character_escape(e);
                return {{{v, v}}, true, v};
            }

            char_set bracket()
            {
                const bool negated = at(U'^');
                if (negated) ++pos_;
                char_set set;
                while (true)
                {
                    if (eof()) throw give_up{};
                    if (at(U']'))
                    {
                        ++pos_;
                        break;
                    }
                    auto a = bracket_atom();
                    if (at(U'-') && pos_ + 1 < p_.size() && !at(U']', 1))
                    {
                        ++pos_;
                        const auto b = bracket_atom();
                        if (!a.single || !b.single || a.value > b.value) throw give_up{};
                        set.push_back({a.value, b.value});
                    }
                    else
                        set.insert(set.end(), a.set.begin(), a.set.end());
                }
                set = normalize(std::move(set));
                return negated ? complement(set) : set;
            }
        };

        enum class op
        {
            chars,
            split,
            begin,
            end,
            word,
            not_word,
            accept
        };

        struct state
        {
            op o;
            std::size_t out = 0;
            std::size_t out2 = 0;
            const char_set* chars = nullptr;
        };

        class program
        {
        public:
            program(const std::vector<node>& nodes, std::size_t root) : nodes_(nodes)
            {
                states.reserve(nodes[root].size + 1);
                states.push_back({.o = op::accept});
                start = compile(root, 0);
            }

            std::vector<state> states;
            std::size_t start = 0;

        private:
            const std::vector<node>& nodes_;

            std::size_t emit(state s)
            {
                states.push_back(s);
                return states.size() - 1;
            }

            // compiles the node in front of the states that begin at next, and gives the first state
            std::size_t compile(std::size_t id, std::size_t next)
            {
                const auto& n = nodes_[id];
                switch (n.k)
                {
                    case kind::chars:
                        return emit({.o = op::chars, .out = next, .chars = &n.chars});
                    case kind::begin:
                        return emit({.o = op::begin, .out = next});
                    case kind::end:
                        return emit({.o = op::end, .out = next});
                    case kind::word:
                        return emit({.o = op::word, .out = next});
                    case kind::not_word:
                        return emit({.o = op::not_word, .out = next});
                    case kind::concat:
                        for (auto i = n.items.size(); i-- > 0;) next = compile(n.items[i], next);
                        return next;
                    case kind::alt:
                    {
                        auto first = compile(n.items.back(), next);
                        for (auto i = n.items.size() - 1; i-- > 0;)
                        {
                            const auto split = emit({.o = op::split});
                            const auto body = compile(n.items[i], next);
                            states[split].out = body;
                            states[split].out2 = first;
                            first = split;
                        }
                        return first;
                    }
                    case kind::repeat:
                        return compile_repeat(n, next);
                    default:
                        throw give_up{};
                }
            }

            // a body without states matches only the empty string, so that any count of it is empty too
            std::size_t compile_repeat(const node& n, std::size_t next)
            {
                const auto body = n.items.front();
                if (nodes_[body].size == 0) return next;
                auto tail = next;
                if (n.unbounded)
                {
                    const auto split = emit({.o = op::split});
                    states[split].out = compile(body, split);
                    states[split].out2 = next;
                    tail = split;
                }
                else
                    for (auto i = n.max - n.min; i > 0; --i)
                    {
                        const auto split = emit({.o = op::split});
                        states[split].out = compile(body, tail);
                        states[split].out2 = next;
                        tail = split;
                    }
                for (auto i = n.min; i > 0; --i) tail = compile(body, tail);
                return tail;
            }
        };

        inline result run(std::string_view pattern_text, std::string_view input_text, const limits& lim)
        {
            const auto pattern = decode(pattern_text);
            const auto input = decode(input_text);
            parser parse(pattern, lim);
            const auto root = parse.parse();
            if (parse.nodes[root].size > parser::state_limit(lim)) throw give_up{};
            const program prog(parse.nodes, root);
            const auto& states = prog.states;

            std::size_t work = 0;
            const auto spend = [&](std::size_t n) {
                if (n > lim.work - work) throw give_up{};
                work += n;
            };
            const auto boundary = [&](std::size_t pos) {
                const bool before = pos > 0 && is_word(input[pos - 1]);
                const bool after = pos < input.size() && is_word(input[pos]);
                return before != after;
            };

            constexpr auto unseen = std::numeric_limits<std::size_t>::max();
            std::vector<std::size_t> seen(states.size(), unseen);
            std::vector<std::size_t> stack;
            // adds the states that the empty string reaches from s at pos, and keeps the ones that consume a
            // character or accept
            const auto close = [&](std::vector<std::size_t>& list, std::size_t s, std::size_t pos) {
                stack.push_back(s);
                while (!stack.empty())
                {
                    const auto t = stack.back();
                    stack.pop_back();
                    if (seen[t] == pos) continue;
                    seen[t] = pos;
                    spend(1);
                    const auto& st = states[t];
                    switch (st.o)
                    {
                        case op::split:
                            stack.push_back(st.out2);
                            stack.push_back(st.out);
                            break;
                        case op::begin:
                            if (pos == 0) stack.push_back(st.out);
                            break;
                        case op::end:
                            if (pos == input.size()) stack.push_back(st.out);
                            break;
                        case op::word:
                            if (boundary(pos)) stack.push_back(st.out);
                            break;
                        case op::not_word:
                            if (!boundary(pos)) stack.push_back(st.out);
                            break;
                        case op::chars:
                        case op::accept:
                            list.push_back(t);
                            break;
                        default:
                            throw give_up{};
                    }
                }
            };

            std::vector<std::size_t> current;
            std::vector<std::size_t> next;
            close(current, prog.start, 0);
            for (std::size_t pos = 0;; ++pos)
            {
                for (const auto s : current)
                    if (states[s].o == op::accept) return result::match;
                if (pos == input.size()) return result::no_match;
                next.clear();
                for (const auto s : current)
                {
                    if (states[s].o != op::chars) continue;
                    spend(states[s].chars->size());
                    if (contains(*states[s].chars, input[pos])) close(next, states[s].out, pos + 1);
                }
                close(next, prog.start, pos + 1);
                std::swap(current, next);
            }
        }
    }  // namespace impl

    // tells whether the pattern matches a part of the input, both in UTF-8
    inline result search(std::string_view pattern, std::string_view input, const limits& lim = {})
    {
        try
        {
            return impl::run(pattern, input, lim);
        }
        catch (const impl::give_up&)
        {
            return result::unknown;
        }
    }
}  // namespace cpp_yyjson_codegen::detail::ecma
