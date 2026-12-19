#pragma once
#include <cstddef>
#include <cstdlib>
#include <vector>
#include <memory>

namespace parser {

struct DestructorKeeper{
    void* obj;
    void (*func)(void*);
};

class ArenaAllocator{
public:
    explicit ArenaAllocator(size_t arena_size);
    ~ArenaAllocator();

    ArenaAllocator(ArenaAllocator& o) = delete;
    ArenaAllocator(ArenaAllocator&& o) = delete;
    ArenaAllocator& operator=(ArenaAllocator& o) = delete;
    ArenaAllocator& operator=(ArenaAllocator&& o) = delete;

    template <typename T, typename...Args>
    T* create(Args&&... args) {
        if (alignof(T) > alignof(std::max_align_t)) {
            throw std::bad_alloc{};
        }
        void* mem = alloc(sizeof(T), alignof(T));
        T* obj = new (mem) T(std::forward<Args>(args)...);
        m_destructors.emplace_back(obj, [](void* ptr){static_cast<T*>(ptr)->~T();});
        return obj;
    }
    size_t get_size() const noexcept {return m_size;}
    size_t get_offset() const noexcept {return m_offset;}

private:
    void* alloc(size_t size, size_t align) {
        if (m_size < size) {
            throw std::bad_alloc{};
        }
        if (m_offset+size >= m_size) {
            m_buffer_history.push_back(m_buffer);
            std::byte* buffer = static_cast<std::byte*>(std::malloc(m_size)); 
            m_offset = 0;
            m_buffer = buffer;
        }
        size_t space = m_size-m_offset;
        void* ptr = static_cast<void*>(m_buffer+m_offset);
        std::byte* aligned = static_cast<std::byte*>(std::align(align, size, ptr, space));
        m_offset = static_cast<size_t>(aligned-m_buffer) + size;
        return aligned;
    }
    size_t m_size;
    size_t m_offset=0;
    std::byte* m_buffer=nullptr;
    std::vector<DestructorKeeper> m_destructors;
    std::vector<std::byte*> m_buffer_history;
};

} // namespace parser
