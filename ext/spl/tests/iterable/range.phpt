--TEST--
iterable\range()
--FILE--
<?php
use function iterable\{collect, range, take};

/* The limits are printed by name, so that the output does not depend on the size of int. */
function show(array $values): string {
    return '[' . implode(',', array_map(fn($v) => match (true) {
        $v === null => 'null',
        $v > PHP_INT_MAX - 10 => 'MAX' . ($v === PHP_INT_MAX ? '' : '-' . (PHP_INT_MAX - $v)),
        $v < PHP_INT_MIN + 10 => 'MIN' . ($v === PHP_INT_MIN ? '' : '+' . ($v - PHP_INT_MIN)),
        default => (string) $v,
    }, $values)) . ']';
}

foreach ([[0, 3], [1, 1], [3, 1], [0, 5, 2], [0, 6, 2], [5, 1, -2], [1, 5, -1], [-2, 2],
        [PHP_INT_MAX - 1], [PHP_INT_MIN + 1, PHP_INT_MIN, -1], [PHP_INT_MAX, PHP_INT_MAX], [PHP_INT_MIN, PHP_INT_MAX, PHP_INT_MAX],
        [PHP_INT_MAX, PHP_INT_MIN, PHP_INT_MIN], [PHP_INT_MIN, PHP_INT_MIN, PHP_INT_MIN]] as $args) {
    echo show($args), ': ', show(collect(range(...$args))), "\n";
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
[MAX-1]: [MAX-1,MAX]
[MIN+1,MIN,-1]: [MIN+1,MIN]
[MAX,MAX]: [MAX]
[MIN,MAX,MAX]: [MIN,-1,MAX-1]
[MAX,MIN,MIN]: [MAX,-1]
[MIN,MIN,MIN]: [MIN]
[0,1,2]
[5,6,7]
[0,-3,-6]
[]
iterable\range(): Argument #3 ($step) cannot be 0
