--TEST--
pack() rejects invalid numeric arguments and propagates conversion exceptions
--FILE--
<?php
$formats = 'cCsSnviIlLNVfgGdeE' . (PHP_INT_SIZE === 8 ? 'qQJP' : '');
$stream = fopen(__FILE__, 'r');
foreach (str_split($formats) as $code) {
    foreach (['', ' ', 'abc', 'INF', 'NAN', [], [1], new stdClass(), $stream] as $invalid) {
        try {
            pack($code, $invalid);
        } catch (TypeError) {
            continue;
        }
        var_dump($code, $invalid);
    }
}
fclose($stream);

foreach ([
    ['i2', 1, []],
    ['C2g', 1, 2, 'abc'],
    ['d*', 1, 2, new stdClass()],
    ['f2N*', 1, 2, 3, []],
] as $args) {
    try {
        pack(...$args);
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}

// A failed string conversion must stop subsequent numeric diagnostics.
foreach (['aC', 'ad'] as $format) {
    try {
        pack($format, new stdClass(), '42x');
    } catch (Error $e) {
        echo $e->getMessage(), "\n";
    }
}

set_error_handler(static function (int $errno, string $message): never {
    throw new ErrorException($message, 0, $errno);
});
foreach ([['C', 42.5], ['i', '42.5'], ['N', '42x'], ['f', '42x'], ['d', '42x']] as $args) {
    try {
        pack(...$args);
    } catch (ErrorException $e) {
        echo $e->getMessage(), "\n";
    }
}
restore_error_handler();
?>
--EXPECT--
pack(): Argument #3 must be of type int for format code 'i', array given
pack(): Argument #4 must be of type float for format code 'g', string given
pack(): Argument #4 must be of type float for format code 'd', stdClass given
pack(): Argument #5 must be of type int for format code 'N', array given
Object of class stdClass could not be converted to string
Object of class stdClass could not be converted to string
Implicit conversion from float 42.5 to int loses precision
Implicit conversion from float-string "42.5" to int loses precision
A non-numeric value encountered
A non-numeric value encountered
A non-numeric value encountered
