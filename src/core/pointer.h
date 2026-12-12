#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

#include "core/constants.h"
#include "core/error.h"
#include "core/platform.h"

namespace lambda {
    template <typename... Ts>
    requires (sizeof...(Ts) > 0 && sizeof...(Ts) <= (1ULL << constants::TAG_BITS) && (std::is_object_v<Ts> && ...) && (!std::is_volatile_v<Ts> && ...))
    class Pointer {
        public:
            template <typename T>
            requires (std::is_same_v<T, Ts> || ...)
            Pointer(T * pointer) {
                if (pointer) {
                    uintptr_t raw = reinterpret_cast<uintptr_t>(pointer);

                    if (raw & constants::TAG_MASK) throw Error("pointer is not aligned");

                    bits = raw | (uintptr_t(indexOf<T, Ts...>()) << constants::TAG_SHIFT);
                }
                else bits = 0;
            }

            LAMBDA_HOST_DEVICE Pointer() : bits(0) {}

            LAMBDA_HOST_DEVICE Pointer(std::nullptr_t) : bits(0) {}

            LAMBDA_HOST_DEVICE explicit operator bool() const { return bits != 0; }

            LAMBDA_HOST_DEVICE bool operator==(const Pointer & p) const { return bits == p.bits; }

            LAMBDA_HOST_DEVICE bool operator!=(const Pointer & p) const { return bits != p.bits; }

            template <typename T>
            requires (std::is_same_v<T, Ts> || ...)
            LAMBDA_HOST_DEVICE friend const T * cast(const Pointer & p) {
                if (p.tag() == indexOf<T, Ts...>()) return reinterpret_cast<T *>(p.pointer());
                else return nullptr;
            }

        protected:
            template <typename F>
            decltype(auto) dispatchHost(F && f) const { return dispatchHost<0, F, Ts...>(tag(), pointer(), std::forward<F>(f)); }

            template <typename F>
            LAMBDA_HOST_DEVICE decltype(auto) dispatch(F && f) const { return dispatch<0, F, Ts...>(tag(), pointer(), std::forward<F>(f)); }

            template <typename F>
            LAMBDA_DEVICE decltype(auto) dispatchDevice(F && f) const { return dispatchDevice<0, F, Ts...>(tag(), pointer(), std::forward<F>(f)); }

        private:
            uintptr_t bits;

            template <int i, typename F, typename U, typename... Us>
            static decltype(auto) dispatchHost(int tag, void * pointer, F && f) {
                if constexpr (sizeof...(Us) > 0)
                    if (i != tag) return dispatchHost<i + 1, F, Us...>(tag, pointer, std::forward<F>(f));

                return f(reinterpret_cast<U *>(pointer));
            }

            template <typename T, typename U, typename... Us>
            LAMBDA_HOST_DEVICE static constexpr int indexOf() {
                if constexpr (std::is_same_v<T, U>) return 0;
                else if constexpr (sizeof...(Us) > 0) return 1 + indexOf<T, Us...>();
                else return -1;
            }

            LAMBDA_HOST_DEVICE int tag() const { return int((bits & constants::TAG_MASK) >> constants::TAG_SHIFT); }

            LAMBDA_HOST_DEVICE void * pointer() const { return reinterpret_cast<void *>(bits & constants::POINTER_MASK); }

            template <int i, typename F, typename U, typename... Us>
            LAMBDA_HOST_DEVICE static decltype(auto) dispatch(int tag, void * pointer, F && f) {
                if constexpr (sizeof...(Us) > 0)
                    if (i != tag) return dispatch<i + 1, F, Us...>(tag, pointer, std::forward<F>(f));

                return f(reinterpret_cast<U *>(pointer));
            }

            template <int i, typename F, typename U, typename... Us>
            LAMBDA_DEVICE static decltype(auto) dispatchDevice(int tag, void * pointer, F && f) {
                if constexpr (sizeof...(Us) > 0)
                    if (i != tag) return dispatchDevice<i + 1, F, Us...>(tag, pointer, std::forward<F>(f));

                return f(reinterpret_cast<U *>(pointer));
            }
    };
}