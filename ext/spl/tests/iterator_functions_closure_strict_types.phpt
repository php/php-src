--TEST--
iterator_*() functions called through a Closure from a strict_types file
--FILE--
<?php
declare(strict_types=1);

function test(string $name, Closure $fn): void {
    try {
        $result = json_encode($fn());
        echo $name, ': ', $result, "\n";
    } catch (TypeError $e) {
        echo $name, ': TypeError: ', $e->getMessage(), "\n";
    }
}

$int = fn (int $x) => $x > 1;

test('reduce', fn () => (iterator_reduce(...))([1, 2, 3], fn (int $c, int $v) => $c + $v, 0));
test('reduce strict', fn () => (iterator_reduce(...))(['1'], fn (int $c, int $v) => $c + $v, 0));
test('find', fn () => (iterator_find(...))([1, 2, 3], $int));
test('find strict', fn () => (iterator_find(...))(['1'], $int));
test('find_key', fn () => (iterator_find_key(...))([1, 2, 3], $int));
test('find_key strict', fn () => (iterator_find_key(...))(['1'], $int));
test('any', fn () => (iterator_any(...))([1, 2, 3], $int));
test('any strict', fn () => (iterator_any(...))(['1'], $int));
test('all', fn () => (iterator_all(...))([1, 2, 3], $int));
test('all strict', fn () => (iterator_all(...))(['1'], $int));
test('map', fn () => iterator_to_array((iterator_map(...))([1, 2], fn (int $x) => $x * 2)));
test('map strict', fn () => iterator_to_array((iterator_map(...))(['1'], fn (int $x) => $x * 2)));
test('filter', fn () => iterator_to_array((iterator_filter(...))([1, 2], $int)));
test('filter strict', fn () => iterator_to_array((iterator_filter(...))(['1'], $int)));
test('fromCallable', fn () => Closure::fromCallable('iterator_reduce')(['1'], fn (int $c, int $v) => $c + $v, 0));

?>
--EXPECTF--
reduce: 6
reduce strict: TypeError: {closure:%s}(): Argument #2 ($v) must be of type int, string given
find: 2
find strict: TypeError: {closure:%s}(): Argument #1 ($x) must be of type int, string given
find_key: 1
find_key strict: TypeError: {closure:%s}(): Argument #1 ($x) must be of type int, string given
any: true
any strict: TypeError: {closure:%s}(): Argument #1 ($x) must be of type int, string given
all: false
all strict: TypeError: {closure:%s}(): Argument #1 ($x) must be of type int, string given
map: [2,4]
map strict: TypeError: {closure:%s}(): Argument #1 ($x) must be of type int, string given
filter: {"1":2}
filter strict: TypeError: {closure:%s}(): Argument #1 ($x) must be of type int, string given
fromCallable: TypeError: {closure:%s}(): Argument #2 ($v) must be of type int, string given
