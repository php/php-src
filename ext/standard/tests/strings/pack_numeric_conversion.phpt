--TEST--
pack() converts numeric arguments and reports lossy conversions
--FILE--
<?php
$integerFormats = 'cCsSnviIlLNV' . (PHP_INT_SIZE === 8 ? 'qQJP' : '');
foreach (str_split($integerFormats) as $code) {
    $format = $code . '*';
    $data = pack($format, null, false, true, 42, 42.0, '42', ' 42.0 ', '4.2e1');
    $result = unpack($format, $data);
    if ($result !== [1 => 0, 0, 1, 42, 42, 42, 42, 42]) {
        var_dump($code, $result);
    }
}

foreach (str_split('fgGdeE') as $code) {
    $format = $code . '*';
    $data = pack($format, null, false, true, 42, 1.5, '42', ' 42.5 ', '1e3');
    $result = unpack($format, $data);
    if ($result !== [1 => 0.0, 0.0, 1.0, 42.0, 1.5, 42.0, 42.5, 1000.0]) {
        var_dump($code, $result);
    }

    [, $zero, $inf, $nan] = unpack($format, pack($format, '-0', INF, NAN));
    if (fdiv(1.0, $zero) !== -INF || $inf !== INF || !is_nan($nan)) {
        var_dump($code, $zero, $inf, $nan);
    }
}

var_dump(bin2hex(pack('C*', 42.5, '42.5', '42x')));
var_dump(unpack('d', pack('d', '42x'))[1]);
?>
--EXPECTF--
Deprecated: Implicit conversion from float 42.5 to int loses precision in %s on line %d

Deprecated: Implicit conversion from float-string "42.5" to int loses precision in %s on line %d

Warning: A non-numeric value encountered in %s on line %d
string(6) "2a2a2a"

Warning: A non-numeric value encountered in %s on line %d
float(42)
