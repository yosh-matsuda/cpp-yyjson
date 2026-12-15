# Upgrade from 2.4.0 to 2.4.1 { #upgrading-from-240-to-241 }

If you upgraded to 2.4.0, check any code that relies on `push_back` running only once per input element. In 2.4.1, the reader again reads ordinary ranges directly, including Boost containers and classes derived from standard containers. A field of such a type no longer forces the reader to build a document for the whole input. This can also change [which error appears first](upgrade-24.md#inputs-with-multiple-conversion-errors).

If `push_back` only stores elements, no adapter is needed. If it also updates an external counter, for example, a [fallback to a document](api-functions.md#direct-reads-and-the-fallback-to-a-document) can increment the counter twice for the same element, even on a successful read.

To prevent repeated delivery during fallback, specialize [`yyjson::array_sink<T>`](conversions.md#read-only-array-sinks) and move the operation into `append`. Check these restrictions first:

*   Registering a sink makes `T` read-only.
*   A readable `one_of_variant` cannot contain a registered sink in any alternative.
*   An `extra_items` tail still uses `clear` and `push_back`, not `append`.

**Next:** [Upgrade from 2.4 to 2.5](upgrade-25.md)
