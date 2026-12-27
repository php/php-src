--TEST--
GH-26483 (Array functions continue comparing after a comparison has thrown)
--EXTENSIONS--
gmp
--FILE--
<?php

function test(string $name, Closure $function): void {
    try {
        $function();
        echo "$name: no exception\n";
    } catch (ValueError $e) {
        echo $name, ": ", $e->getMessage(), $e->getPrevious() ? " (chained)" : "", "\n";
    }
}

$numbers = [gmp_init(1), gmp_init(2), gmp_init(3)];

test('in_array', fn() => in_array('abc', $numbers));
test('array_search', fn() => array_search('abc', $numbers));
test('array_keys', fn() => array_keys($numbers, 'abc'));
test('sort', function () use ($numbers) {
    $array = ['abc', ...$numbers];
    sort($array);
});

?>
--EXPECT--
in_array: Number is not an integer string
array_search: Number is not an integer string
array_keys: Number is not an integer string
sort: Number is not an integer string
