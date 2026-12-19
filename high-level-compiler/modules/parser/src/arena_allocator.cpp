#include "parser/arena_allocator.hpp"

namespace parser {

ArenaAllocator::ArenaAllocator(size_t arena_size)
    : m_size{arena_size} 
{
    m_buffer = static_cast<std::byte*>(std::malloc(arena_size));
}

ArenaAllocator::~ArenaAllocator() {
    for (auto it=m_destructors.rbegin(); it!=m_destructors.rend(); it++) {
        it->func(it->obj);
    }
    std::free(m_buffer);
    for (auto& b : m_buffer_history) {
        std::free(b);
    }
}

} // namespace parser
