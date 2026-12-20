--TEST--
iterable\*: arguments are validated when the function is called
--FILE--
<?php
use function iterable\{map, filter, take, skip, chunk, concat, zip, first, count, collect, reduce};

foreach ([
    fn() => map(1, 'strlen'),
    fn() => map([], 'undefined_function'),
    fn() => filter([], null),
    fn() => take([], -1),
    fn() => skip([], -1),
    fn() => chunk([], 0),
    fn() => concat([], 1),
    fn() => concat(a: []),
    fn() => zip([], new stdClass),
    fn() => first('x'),
    fn() => count(new ArrayObject([1, 2])),
    fn() => count(1),
    fn() => reduce([], 1),
] as $f) {
    try {
        var_dump($f());
    } catch (Error $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}

echo "-- return type\n";
foreach (['map', 'filter', 'take', 'skip', 'chunk', 'concat', 'zip', 'range'] as $name) {
    $r = new ReflectionFunction("iterable\\$name");
    echo $name, ': ', $r->getReturnType(), ' ', json_encode($r->isGenerator()), "\n";
}
?>
--EXPECT--
TypeError: iterable\map(): Argument #1 ($iterable) must be of type Traversable|array, int given
TypeError: iterable\map(): Argument #2 ($callback) must be a valid callback, function "undefined_function" not found or invalid function name
TypeError: iterable\filter(): Argument #2 ($callback) must be a valid callback, no array or string given
ValueError: iterable\take(): Argument #2 ($length) must be greater than or equal to 0
ValueError: iterable\skip(): Argument #2 ($offset) must be greater than or equal to 0
ValueError: iterable\chunk(): Argument #2 ($size) must be greater than 0
TypeError: iterable\concat(): Argument #2 must be of type Traversable|array, int given
ArgumentCountError: Internal function iterable\concat() does not accept named variadic arguments
TypeError: iterable\zip(): Argument #2 must be of type Traversable|array, stdClass given
TypeError: iterable\first(): Argument #1 ($iterable) must be of type Traversable|array, string given
int(2)
TypeError: iterable\count(): Argument #1 ($iterable) must be of type Traversable|array, int given
TypeError: iterable\reduce(): Argument #2 ($callback) must be a valid callback, no array or string given
-- return type
map: Traversable|array true
filter: Traversable|array true
take: Traversable|array true
skip: Traversable|array true
chunk: Traversable|array true
concat: Traversable|array true
zip: Traversable|array true
range: Traversable|array true
