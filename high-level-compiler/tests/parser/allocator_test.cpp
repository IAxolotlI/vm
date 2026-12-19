#include <catch2/catch_test_macros.hpp>
#include "parser/arena_allocator.hpp"
#include <list>

TEST_CASE("Single allocation", "[arena_alloc]") {
    using namespace parser;
    ArenaAllocator arena{20};
    int* a = arena.create<int>(10);
    REQUIRE(*a == 10);
}

TEST_CASE("Linear allocation", "[arena_alloc]") {
    using namespace parser;
    ArenaAllocator arena{5000};
    std::vector<int*> vec{};
    for (int i=0; i<1000; ++i) {
        int* a = arena.create<int>(i);
        vec.push_back(a);
    }    
    for (size_t i=0; i<1000; ++i) {
        int* a = vec[i];
        REQUIRE(*a == i);
    }    
    int* a = vec[0];
    for (size_t i=0; i<1000; ++i) {
        REQUIRE(*a == i);
        a += 1;
    }    
}

TEST_CASE("Reallocation", "[arena_alloc]") {
    using namespace parser;
    ArenaAllocator arena{100};
    std::vector<int*> vec{};
    for (int i=0; i<1000; ++i) {
        int* a = arena.create<int>(i);
        vec.push_back(a);
    }    
    for (size_t i=0; i<1000; ++i) {
        int* a = vec[i];
        REQUIRE(*a == i);
    }
}

TEST_CASE("Destructor call", "[arena_alloc]") {
    using namespace parser;
    static int aaa=100;
    static int bbb=100;
    {
        ArenaAllocator arena{5000};
        struct A{
            A() {};
            ~A() {aaa = 0;}
        };
        struct B{
            B(int b): m_bb(b) {};
            ~B() {bbb = m_bb;}
            int m_bb;
        };
        A* a = arena.create<A>();
        B* b = arena.create<B>(11);
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
    }
    REQUIRE(aaa == 0);
    REQUIRE(bbb == 11);
}

TEST_CASE("Alignment", "[arena_alloc]") {
    using namespace parser;
    struct A {
        A(int a, char b): m_a{a}, m_b{b} {}
        int m_a;
        char m_b;
    };
    ArenaAllocator arena{100};
    std::list<A*> a_list{};
    for (char i=0; i<100; ++i) {
        A* a = arena.create<A>(i, i);
        a_list.push_back(a);
    }
    char i=0;
    for (auto it=a_list.begin(); it!=a_list.end(); it++) {
        A* a = *it; 
        REQUIRE(a->m_a == i);
        REQUIRE(a->m_b == i);
        ++i;
    }
}

// Все что ниже - нейрослоп
// WARN: нейрослоп
TEST_CASE("Allocations do not overlap after alignment padding", "[arena_alloc]") {
    parser::ArenaAllocator arena{64};

    char* first = arena.create<char>('a');
    int* number = arena.create<int>(123456);
    char* last = arena.create<char>('z');

    REQUIRE(*first == 'a');
    REQUIRE(*number == 123456);
    REQUIRE(*last == 'z');

    auto* number_begin = reinterpret_cast<std::byte*>(number);
    auto* last_begin = reinterpret_cast<std::byte*>(last);

    REQUIRE(last_begin >= number_begin + sizeof(int));
}

// WARN: нейрослоп
TEST_CASE("Allocation can use the full arena capacity", "[arena_alloc]") {
    parser::ArenaAllocator arena{sizeof(int)};

    int* value = arena.create<int>(42);

    REQUIRE(*value == 42);
}

// WARN: нейрослоп
TEST_CASE("Object larger than arena is rejected", "[arena_alloc]") {
    parser::ArenaAllocator arena{sizeof(int)};

    REQUIRE_THROWS_AS(arena.create<double>(3.14), std::bad_alloc);
}

// WARN: нейрослоп
TEST_CASE("Over-aligned types are rejected", "[arena_alloc]") {
    struct alignas(64) OverAligned {
        int value;
    };

    parser::ArenaAllocator arena{256};

    REQUIRE_THROWS_AS(arena.create<OverAligned>(), std::bad_alloc);
}

// WARN: нейрослоп
TEST_CASE("Exact-size allocation fits in an arena", "[arena_alloc]") {
    parser::ArenaAllocator arena{sizeof(int)};

    int* value = arena.create<int>(42);

    REQUIRE(*value == 42);
}

// WARN: нейрослоп
TEST_CASE("Allocation after alignment padding does not overlap", "[arena_alloc]") {
    parser::ArenaAllocator arena{64};

    char* first = arena.create<char>('a');
    int* number = arena.create<int>(123456);
    char* last = arena.create<char>('z');

    REQUIRE(*first == 'a');
    REQUIRE(*number == 123456);
    REQUIRE(*last == 'z');

    auto* number_end =
        reinterpret_cast<std::byte*>(number) + sizeof(int);
    auto* last_address = reinterpret_cast<std::byte*>(last);

    REQUIRE(last_address >= number_end);
}

// WARN: нейрослоп
TEST_CASE("Allocations satisfy ordinary alignment", "[arena_alloc]") {
    struct Mixed {
        char tag;
        double value;
        int id;
    };

    parser::ArenaAllocator arena{256};
    std::vector<Mixed*> nodes;

    for (int i = 0; i < 20; ++i) {
        auto* node = arena.create<Mixed>(Mixed{'x', 3.5, i});
        nodes.push_back(node);

        REQUIRE(reinterpret_cast<std::uintptr_t>(node) % alignof(Mixed) == 0);
    }

    for (size_t i = 0; i < 20; ++i) {
        REQUIRE(nodes[i]->tag == 'x');
        REQUIRE(nodes[i]->value == 3.5);
        REQUIRE(nodes[i]->id == i);
    }
}

// WARN: нейрослоп
TEST_CASE("Rollover preserves pointers into earlier buffers", "[arena_alloc]") {
    parser::ArenaAllocator arena{16};

    std::vector<int*> values;
    for (int i = 0; i < 100; ++i) {
        values.push_back(arena.create<int>(i));
    }

    for (size_t i = 0; i < 100; ++i) {
        REQUIRE(*values[i] == i);
    }
}

// WARN: нейрослоп
struct Node {
    static inline int destroyed = 0;

    std::string text;
    std::vector<int> children;

    Node(std::string t, std::vector<int> c)
        : text(std::move(t)), children(std::move(c)) {}

    ~Node() {
        ++destroyed;
    }
};

// WARN: нейрослоп
TEST_CASE("AST-like objects with non-trivial members are destroyed", "[arena_alloc]") {

    Node::destroyed = 0;

    {
        parser::ArenaAllocator arena{128};
        arena.create<Node>("identifier", std::vector<int>{1, 2, 3});
        arena.create<Node>("expression", std::vector<int>{4, 5});
        REQUIRE(Node::destroyed == 0);
    }

    REQUIRE(Node::destroyed == 2);
}

// WARN: нейрослоп
TEST_CASE("Destruction happens in reverse construction order", "[arena_alloc]") {
    struct Node {
        int id;
        std::vector<int>* destruction_order;

        Node(int i, std::vector<int>* order)
            : id{i}, destruction_order{order} {}

        ~Node() {
            destruction_order->push_back(id);
        }
    };

    std::vector<int> order;
    {
        parser::ArenaAllocator arena{128};
        arena.create<Node>(1, &order);
        arena.create<Node>(2, &order);
        arena.create<Node>(3, &order);
    }

    REQUIRE(order == std::vector<int>{3, 2, 1});
}

// WARN: нейрослоп
TEST_CASE("A throwing constructor does not break later allocations", "[arena_alloc]") {
    struct ThrowsOnDemand {
        explicit ThrowsOnDemand(bool should_throw) {
            if (should_throw) {
                throw std::runtime_error("construction failed");
            }
        }
    };

    parser::ArenaAllocator arena{128};

    REQUIRE_THROWS_AS(arena.create<ThrowsOnDemand>(true), std::runtime_error);

    auto* value = arena.create<int>(7);
    REQUIRE(*value == 7);
}

// WARN: нейрослоп
TEST_CASE("Object larger than the arena is rejected", "[arena_alloc]") {
    parser::ArenaAllocator arena{sizeof(int)};

    REQUIRE_THROWS_AS(arena.create<double>(3.14), std::bad_alloc);
}

// WARN: нейрослоп
TEST_CASE("Over-aligned object is rejected", "[arena_alloc]") { 
    struct alignas(64) OverAligned {
        int value;
    };

    parser::ArenaAllocator arena{256};

    REQUIRE_THROWS_AS(arena.create<OverAligned>(), std::bad_alloc);
}
