#pragma once

using stdx::collections::Vector;

/**
 * @namespace stdx::net::http
 * @brief HTTP client types in the shape of {@code java.net.http}.
 */
export namespace stdx::net::http {
    /**
     * @class HttpHeaders
     * @brief A case-insensitive, ordered multimap of HTTP header fields.
     *
     * HTTP field names are case-insensitive (RFC 9110), so lookups fold case,
     * but insertion order is preserved because it is observable on the wire and
     * some fields (e.g. {@code Set-Cookie}) legitimately repeat. The analogue of
     * {@code java.net.http.HttpHeaders}, minus the immutability — a request
     * builds these up, a response hands them back.
     */
    class HttpHeaders {
    private:
        /// One stored field: the name as written, plus its value.
        struct Field {
            String name; ///< The field name in the case it was added with.
            String value; ///< The field value.
        };
        Vector<Field> _fields; ///< All fields, in insertion order.

        /**
         * @brief Case-insensitive ASCII equality for field-name matching.
         * @param a The first name.
         * @param b The second name.
         * @return true if equal ignoring ASCII case.
         */
        [[nodiscard]]
        static bool name_equal(StringView a, StringView b) noexcept {
            if (a.size() != b.size()) {
                return false;
            }
            for (usize i = 0; i < a.size(); ++i) {
                char ca = a[i];
                char cb = b[i];
                if (ca >= 'A' && ca <= 'Z') {
                    ca = static_cast<char>(ca + 32);
                }
                if (cb >= 'A' && cb <= 'Z') {
                    cb = static_cast<char>(cb + 32);
                }
                if (ca != cb) {
                    return false;
                }
            }
            return true;
        }
    public:
        HttpHeaders() = default;

        /**
         * @brief Appends a field, keeping any existing field of the same name.
         * @param name The field name.
         * @param value The field value.
         *
         * Appends rather than replaces because repeated fields are meaningful in
         * HTTP; use @ref set when a single value should win.
         */
        void add(StringView name, StringView value) {
            _fields.push_back(Field {
                .name = String(name),
                .value = String(value),
            });
        }

        /**
         * @brief Sets a field, removing any existing fields of the same name first.
         * @param name The field name.
         * @param value The field value.
         */
        void set(StringView name, StringView value) {
            remove(name);
            add(name, value);
        }

        /**
         * @brief Removes every field with the given name.
         * @param name The field name to remove (case-insensitive).
         */
        void remove(StringView name) {
            Vector<Field> kept;
            for (Field& field : _fields) {
                if (!name_equal(field.name, name)) {
                    kept.push_back(Ops::move(field));
                }
            }
            _fields = Ops::move(kept);
        }

        /**
         * @brief Whether any field with the given name is present.
         * @param name The field name (case-insensitive).
         * @return true if at least one such field exists.
         */
        [[nodiscard]]
        bool contains(StringView name) const noexcept {
            for (const Field& field : _fields) {
                if (name_equal(field.name, name)) {
                    return true;
                }
            }
            return false;
        }

        /**
         * @brief The first value for a field name.
         * @param name The field name (case-insensitive).
         * @return The value, or an empty Optional if no such field exists.
         *
         * "First" by insertion order, which for a field that should appear once
         * is simply its value.
         */
        [[nodiscard]]
        Optional<StringView> first(StringView name) const noexcept {
            for (const Field& field : _fields) {
                if (name_equal(field.name, name)) {
                    return StringView(field.value);
                }
            }
            return nullopt;
        }

        /**
         * @brief Every value for a field name, in order.
         * @param name The field name (case-insensitive).
         * @return The matching values.
         */
        [[nodiscard]]
        Vector<StringView> all(StringView name) const {
            Vector<StringView> values;
            for (const Field& field : _fields) {
                if (name_equal(field.name, name)) {
                    values.push_back(StringView(field.value));
                }
            }
            return values;
        }

        /**
         * @brief The number of stored fields.
         * @return The field count.
         */
        [[nodiscard]]
        usize size() const noexcept {
            return _fields.size();
        }

        /**
         * @brief Whether there are no fields.
         * @return true if empty.
         */
        [[nodiscard]]
        bool empty() const noexcept {
            return _fields.empty();
        }

        /**
         * @brief Invokes @p callback once per field, in insertion order.
         * @tparam Fn
         * @param callback A callable taking {@code (StringView name, StringView value)}.
         *
         * The enumeration path used to serialize a request and to inspect a
         * response without exposing the internal storage type.
         */
        template <typename Fn>
        void for_each(Fn&& callback) const {
            for (const Field& field : _fields) {
                callback(StringView(field.name), StringView(field.value));
            }
        }
    };
}
