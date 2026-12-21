--TEST--
Leap year formatting with years outside the signed 32-bit range
--SKIPIF--
<?php
if (PHP_INT_SIZE !== 8) die('skip 64-bit only');
?>
--INI--
date.timezone=UTC
--FILE--
<?php
foreach ([
    '1900-02-01',
    '2000-02-01',
    '+2147483700-02-01',
    '+2147483796-02-01',
    '-2147483700-02-01',
    '-2147483796-02-01',
] as $input) {
    $date = new DateTimeImmutable($input);
    $timestamp = $date->getTimestamp();
    echo $input, ': ';
    var_dump(date('L', $timestamp), gmdate('L', $timestamp), idate('L', $timestamp), $date->format('L'));
}
?>
--EXPECT--
1900-02-01: string(1) "0"
string(1) "0"
int(0)
string(1) "0"
2000-02-01: string(1) "1"
string(1) "1"
int(1)
string(1) "1"
+2147483700-02-01: string(1) "0"
string(1) "0"
int(0)
string(1) "0"
+2147483796-02-01: string(1) "1"
string(1) "1"
int(1)
string(1) "1"
-2147483700-02-01: string(1) "0"
string(1) "0"
int(0)
string(1) "0"
-2147483796-02-01: string(1) "1"
string(1) "1"
int(1)
string(1) "1"
