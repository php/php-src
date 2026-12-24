--TEST--
array_sum() and array_product() retain ordered arithmetic through numeric runs and holes
--FILE--
<?php
function sameNumber(int|float $actual, int|float $expected): bool {
    if (gettype($actual) !== gettype($expected)) {
        return false;
    }
    if (is_int($actual)) {
        return $actual === $expected;
    }
    return (is_nan($actual) && is_nan($expected))
        || pack('E', $actual) === pack('E', $expected);
}

function check(array $values): void {
    $sum = 0;
    $product = 1;
    foreach ($values as $value) {
        $sum += $value;
        $product *= $value;
    }
    if (!sameNumber(array_sum($values), $sum)
        || !sameNumber(array_product($values), $product)) {
        throw new Exception('Ordered numeric result changed');
    }
}

$patterns = [
    [1.5, 2, 0.5, -1],
    [1.0, PHP_INT_MAX, PHP_INT_MIN, 1],
    [1.0e30, 1, -1.0e30, 1.0],
    [-0.0, 0, -1, 0.0],
    [1.0e300, 1000000000, 1.0e-300, -2],
    [1.0e-300, 1.0e-100, 1.0e300, 2],
    [INF, -INF, NAN, 0],
    [1, PHP_INT_MAX, 1, PHP_INT_MIN],
    // Long prefix before the first double.
    [1, 2, 0.5, -1],
    [3, -7, 1.0e300, 1.0e10, -1.0e300],
    // Long overflow turns the accumulator into a double mid-array.
    [PHP_INT_MAX, 2, 3, -1, 0.5],
    [PHP_INT_MIN, -1, 1, PHP_INT_MAX],
];
$reference = 2.5;
foreach ($patterns as $pattern) {
    for ($length = 0; $length <= 12; $length++) {
        foreach ([false, true] as $hash) {
            $values = [];
            for ($i = 0; $i < $length; $i++) {
                $key = $hash ? "key$i" : $i;
                $values[$key] = $pattern[$i % count($pattern)];
            }
            check($values);
            // End with a reference, which goes through the generic path.
            if ($length > 0) {
                $key = $hash ? 'key' . ($length - 1) : $length - 1;
                $values[$key] = &$reference;
                check($values);
            }
            // Leave holes, including in the first slot.
            for ($i = 0; $i < $length; $i += 3) {
                unset($values[$hash ? "key$i" : $i]);
            }
            check($values);
        }
    }
}
echo "OK\n";
?>
--EXPECT--
OK
