--TEST--
iterator_*(): callbacks follow the strict_types of the file that called the function
--FILE--
<?php
declare(strict_types=1);

require __DIR__ . '/lazy_iterator_strict_types.inc';

function test(string $label, callable $f) {
    echo $label, ': ';
    try {
        var_dump($f());
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}

$intOnly = fn (int $x) => $x * 2;

echo "terminal functions:\n";
test('reduce', fn () => iterator_reduce(['1'], fn (int $c, int $x) => $c + $x, 0));
test('find', fn () => iterator_find(['1'], $intOnly));
test('find_key', fn () => iterator_find_key(['1'], $intOnly));
test('any', fn () => iterator_any(['1'], $intOnly));
test('all', fn () => iterator_all(['1'], $intOnly));
test('internal callback', fn () => iterator_reduce(['3'], str_repeat(...), 'a'));

echo "lazy functions:\n";
test('map current()', fn () => iterator_map(['1'], $intOnly)->current());
test('map iterator_to_array()', fn () => iterator_to_array(iterator_map(['1'], $intOnly)));
test('filter iterator_to_array()', fn () => iterator_to_array(iterator_filter(['1'], $intOnly)));
test('map foreach', function () use ($intOnly) {
    foreach (iterator_map(['1'], $intOnly) as $v) {
        return $v;
    }
});
test('map spread', fn () => [...iterator_map(['1'], $intOnly)]);
test('map yield from', function () use ($intOnly) {
    $gen = (function () use ($intOnly) {
        yield from iterator_map(['1'], $intOnly);
    })();
    return iterator_to_array($gen);
});
test('map internal callback', fn () => iterator_to_array(iterator_map([123], strlen(...))));
test('valid values', fn () => iterator_to_array(iterator_map(iterator_filter([1, 2], fn (int $x) => $x > 1), $intOnly)));

echo "created in a strict file, consumed in a weak file:\n";
weak_consume(iterator_map(['1'], $intOnly));
weak_to_array(iterator_filter(['1'], $intOnly));

echo "created in a weak file, consumed in a strict file:\n";
foreach (weak_make_map($intOnly) as $v) {
    var_dump($v);
}
var_dump(iterator_to_array(weak_make_map($intOnly)));
test('strict terminal over weak map', fn () => iterator_find(weak_make_map($intOnly), fn (string $x) => true));

echo "stack trace of a callback called from a weak iterator in a strict file:\n";
foreach (weak_make_map(fn ($x) => (new Exception)->getTraceAsString()) as $v) {
    echo $v, "\n";
}

echo "return types follow the file of the callback:\n";
test('return type', function () {
    foreach (iterator_map([1], fn ($x): int => '5') as $v) {
        return $v;
    }
});
?>
--EXPECTF--
terminal functions:
reduce: {closure:{closure:%s:18}:18}(): Argument #2 ($x) must be of type int, string given%S
find: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
find_key: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
any: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
all: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
internal callback: str_repeat(): Argument #2 ($times) must be of type int, string given
lazy functions:
map current(): {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
map iterator_to_array(): {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
filter iterator_to_array(): {closure:%s:15}(): Argument #1 ($x) must be of type int, string given
map foreach: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given, called in %s on line 30
map spread: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given, called in %s on line 34
map yield from: {closure:%s:15}(): Argument #1 ($x) must be of type int, string given, called in %s on line 37
map internal callback: strlen(): Argument #1 ($string) must be of type string, int given
valid values: array(1) {
  [1]=>
  int(4)
}
created in a strict file, consumed in a weak file:
{closure:%s:15}(): Argument #1 ($x) must be of type int, string given
{closure:%s:15}(): Argument #1 ($x) must be of type int, string given
created in a weak file, consumed in a strict file:
int(2)
array(1) {
  [0]=>
  int(2)
}
strict terminal over weak map: {closure:{closure:%s:53}:53}(): Argument #1 ($x) must be of type string, int given%S
stack trace of a callback called from a weak iterator in a strict file:
#0 [internal function]: {closure:%s:56}('1')
#1 %s(56): iterator_map()
#2 {main}
return types follow the file of the callback:
return type: {closure:{closure:%s:61}:62}(): Return value must be of type int, string returned
