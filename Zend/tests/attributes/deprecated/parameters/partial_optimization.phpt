--TEST--
Deprecated parameters are reported once per binding in array_map(), pipes and nested partials
--FILE--
<?php
function add(#[Deprecated] $x = 0, #[Deprecated] $old = 0) { return $x + $old; }
set_error_handler(static function ($level, $message) { echo "$message\n"; });
array_map(add(?, 1), []);
echo "empty\n";
echo implode(',', array_map(add(?, 1), [1, 2])), "\n";
echo (2 |> add(?, 1)), "\n";
$reversed = add(old: ?, x: ?);
try {
    $reversed(1);
} catch (ArgumentCountError $e) {
    echo "missing placeholder\n";
}
$nested = $reversed->__invoke(1, ?);
echo "bound\n";
echo (new ReflectionFunction($nested))->invoke(2), "\n";
?>
--EXPECT--
add(): Passing argument #2 ($old) is deprecated
empty
add(): Passing argument #2 ($old) is deprecated
add(): Passing argument #1 ($x) is deprecated
add(): Passing argument #1 ($x) is deprecated
2,3
add(): Passing argument #2 ($old) is deprecated
add(): Passing argument #1 ($x) is deprecated
3
missing placeholder
add(): Passing argument #2 ($old) is deprecated
bound
add(): Passing argument #1 ($x) is deprecated
3
