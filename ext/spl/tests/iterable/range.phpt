--TEST--
iterable\range()
--FILE--
<?php
use function iterable\{collect, range, take};

foreach ([[0, 3], [1, 1], [3, 1], [0, 5, 2], [0, 6, 2], [5, 1, -2], [1, 5, -1], [-2, 2],
        [PHP_INT_MAX - 1], [PHP_INT_MIN + 1, PHP_INT_MIN, -1], [PHP_INT_MAX, PHP_INT_MAX], [PHP_INT_MIN, PHP_INT_MAX, PHP_INT_MAX],
        [PHP_INT_MAX, PHP_INT_MIN, PHP_INT_MIN], [PHP_INT_MIN, PHP_INT_MIN, PHP_INT_MIN]] as $args) {
    echo json_encode($args), ': ', json_encode(collect(range(...$args))), "\n";
}
echo json_encode(collect(take(range(), 3), true)), "\n";
echo json_encode(collect(take(range(5), 3), true)), "\n";
echo json_encode(collect(take(range(0, PHP_INT_MIN, -3), 3), true)), "\n";
echo json_encode(collect(range(step: -1))), "\n";
try {
    range(0, 1, 0);
} catch (ValueError $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
[0,3]: [0,1,2,3]
[1,1]: [1]
[3,1]: []
[0,5,2]: [0,2,4]
[0,6,2]: [0,2,4,6]
[5,1,-2]: [5,3,1]
[1,5,-1]: []
[-2,2]: [-2,-1,0,1,2]
[9223372036854775806]: [9223372036854775806,9223372036854775807]
[-9223372036854775807,-9223372036854775808,-1]: [-9223372036854775807,-9223372036854775808]
[9223372036854775807,9223372036854775807]: [9223372036854775807]
[-9223372036854775808,9223372036854775807,9223372036854775807]: [-9223372036854775808,-1,9223372036854775806]
[9223372036854775807,-9223372036854775808,-9223372036854775808]: [9223372036854775807,-1]
[-9223372036854775808,-9223372036854775808,-9223372036854775808]: [-9223372036854775808]
[0,1,2]
[5,6,7]
[0,-3,-6]
[]
iterable\range(): Argument #3 ($step) cannot be 0
