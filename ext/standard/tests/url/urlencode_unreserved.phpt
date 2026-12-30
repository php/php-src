--TEST--
urlencode() and rawurlencode() preserve unreserved bytes across block boundaries
--FILE--
<?php
$common = 'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.';
foreach ([0, 1, 2, 15, 16, 17, 31, 32, 33] as $len) {
    $prefix = str_repeat('a', $len);
    for ($i = 0; $i < 256; $i++) {
        $byte = chr($i);
        $encoded = str_contains($common, $byte) ? $byte : sprintf('%%%02X', $i);
        foreach (['', '0123456789abcdef'] as $suffix) {
            $input = $prefix . $byte . $suffix;
            if (urlencode($input) !== $prefix . ($byte === ' ' ? '+' : $encoded) . $suffix
                || rawurlencode($input) !== $prefix . ($byte === '~' ? '~' : $encoded) . $suffix) {
                var_dump($input);
            }
        }
    }
}
foreach (['urlencode', 'rawurlencode'] as $encode) {
    var_dump($encode(''));
    $input = str_repeat('Az09-_.', 5);
    $output = $encode($input);
    $output[0] = 'X';
    var_dump($input[0], $output[0]);
}
?>
--EXPECT--
string(0) ""
string(1) "A"
string(1) "X"
string(0) ""
string(1) "A"
string(1) "X"
