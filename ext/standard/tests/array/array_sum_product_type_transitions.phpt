--TEST--
array_sum() and array_product() preserve double arithmetic across type transitions
--FILE--
<?php
foreach ([[1.5, 2.5, 0.5], ['x' => 1.5, 'y' => 2.5, 'z' => 0.5]] as $values) {
    var_dump(array_sum($values), array_product($values));
}
$ref = 2.5;
$values = [1.5, 0.5, &$ref, '2', 1, 0.5, 2.0];
var_dump(array_sum($values), array_product($values));
var_dump(array_sum([1.0e30, 1.0, -1.0e30]));
var_dump(is_nan(array_sum([INF, -INF])));
var_dump(is_nan(array_product([INF, 0.0])));
var_dump(fdiv(1.0, array_product([1.0, -0.0])));
var_dump(array_sum([PHP_INT_MAX, 1, 0.5]) === (float) PHP_INT_MAX + 1 + 0.5);
$values = [1.5, 2.0, 3.0, 4.5];
unset($values[1]);
var_dump(array_sum($values), array_product($values));
$values = ['x' => 1.5, 'y' => 2.5, 'z' => '3', 'w' => 0.5];
var_dump(array_sum($values), array_product($values));
$values = [1.0, 1.5, 2.0];
unset($values[0]);
var_dump(array_sum($values), array_product($values));
$values = ['a' => 1.5, 'b' => 2.0, 'c' => 3.0];
unset($values['b']);
var_dump(array_sum($values), array_product($values));
foreach (['array_sum', 'array_product'] as $function) {
    $ref = 2.0;
    $warnings = 0;
    $values = [1.5, 0.5, 'invalid', &$ref];
    set_error_handler(function () use (&$ref, &$warnings) {
        $warnings++;
        $ref = 8.0;
    });
    $result = $function($values);
    restore_error_handler();
    var_dump($result, $warnings);
}
var_dump(fdiv(1.0, array_sum([-0.0])));
var_dump(fdiv(1.0, array_product([-0.0])));
?>
--EXPECT--
float(4.5)
float(1.875)
float(4.5)
float(1.875)
float(10)
float(3.75)
float(0)
bool(true)
bool(true)
float(-INF)
bool(true)
float(9)
float(20.25)
float(7.5)
float(5.625)
float(3.5)
float(3)
float(4.5)
float(4.5)
float(10)
int(1)
float(0)
int(1)
float(INF)
float(-INF)
