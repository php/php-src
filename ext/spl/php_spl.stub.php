<?php

/** @generate-class-entries */

namespace {
    /**
     * @param object|string $object_or_class
     * @return array<string, string>|false
     * @refcount 1
     */
    function class_implements($object_or_class, bool $autoload = true): array|false {}

    /**
     * @param object|string $object_or_class
     * @return array<string, string>|false
     * @refcount 1
     */
    function class_parents($object_or_class, bool $autoload = true): array|false {}

    /**
     * @param object|string $object_or_class
     * @return array<string, string>|false
     * @refcount 1
     */
    function class_uses($object_or_class, bool $autoload = true): array|false {}

    function spl_autoload(string $class, ?string $file_extensions = null): void {}

    function spl_autoload_call(string $class): void {}

    function spl_autoload_extensions(?string $file_extensions = null): string {}

    function spl_autoload_functions(): array {}

    function spl_autoload_register(?callable $callback = null, bool $throw = true, bool $prepend = false): bool {}

    function spl_autoload_unregister(callable $callback): bool {}

    /**
     * @return array<string, string>
     * @refcount 1
     */
    #[\Deprecated(message: "use ReflectionExtension::getClassNames() instead", since: "8.6")]
    function spl_classes(): array {}

    /** @refcount 1 */
    #[\Deprecated(message: "consider using spl_object_id() instead", since: "8.6")]
    function spl_object_hash(object $object): string {}

    function spl_object_id(object $object): int {}

    function iterator_apply(Traversable $iterator, callable $callback, ?array $args = null): int {}

    function iterator_count(iterable $iterator): int {}

    function iterator_to_array(iterable $iterator, bool $preserve_keys = true): array {}
}

namespace iterable {
    /** @generator */
    function map(iterable $iterable, callable $callback): \Iterator {}

    /** @generator */
    function filter(iterable $iterable, callable $callback): \Iterator {}

    /** @generator */
    function take(iterable $iterable, int $length): \Iterator {}

    /** @generator */
    function skip(iterable $iterable, int $offset): \Iterator {}

    /** @generator */
    function chunk(iterable $iterable, int $size): \Iterator {}

    /** @generator */
    function concat(iterable ...$iterables): \Iterator {}

    /** @generator */
    function zip(iterable ...$iterables): \Iterator {}

    /** @generator */
    function range(int $start = 0, ?int $end = null, int $step = 1): \Iterator {}

    function reduce(iterable $iterable, callable $callback, mixed $initial = null): mixed {}

    function any(iterable $iterable, callable $callback): bool {}

    function all(iterable $iterable, callable $callback): bool {}

    function first(iterable $iterable): mixed {}

    function first_key(iterable $iterable): mixed {}

    function count(iterable $iterable): int {}

    function collect(iterable $iterable, bool $preserve_keys = false): array {}
}
