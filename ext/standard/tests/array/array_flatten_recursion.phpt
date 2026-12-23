--TEST--
array_flatten() with recursive arrays
--FILE--
<?php
function test(array $array, int $depth): void {
    try {
        $result = array_flatten($array, $depth);
        echo "Depth $depth: count is ", count($result), "\n";
    } catch (Error $e) {
        echo "Depth $depth: ", $e::class, ': ', $e->getMessage(), "\n";
    }
}

echo "The array contains itself:\n";
$direct = [1];
$direct[] = &$direct;
foreach ([0, 1, 2] as $depth) {
    test($direct, $depth);
}
try {
    array_flatten($direct);
} catch (Error $e) {
    echo "Default depth: ", $e::class, ': ', $e->getMessage(), "\n";
}

echo "A nested array contains the outer array:\n";
$indirect = [[1]];
$indirect[0][] = &$indirect;
foreach ([0, 1, 2, 3] as $depth) {
    test($indirect, $depth);
}

echo "No recursion flag stays set after the Error:\n";
var_dump(count(array_flatten([$direct], 2)));
var_dump(count(array_flatten([$indirect[0]], 3)));
?>
--EXPECT--
The array contains itself:
Depth 0: count is 2
Depth 1: count is 3
Depth 2: Error: Recursion detected
Default depth: Error: Recursion detected
A nested array contains the outer array:
Depth 0: count is 1
Depth 1: count is 2
Depth 2: count is 2
Depth 3: Error: Recursion detected
No recursion flag stays set after the Error:
int(3)
int(3)
