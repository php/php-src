--TEST--
ftp_connect(): $port outside 0-65535 must throw instead of aliasing onto a valid port
--EXTENSIONS--
ftp
--FILE--
<?php
foreach ([-1, 65536, 65536 + 2121, PHP_INT_MIN, PHP_INT_MAX] as $port) {
    try {
        ftp_connect('totes.invalid', $port, 1);
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
}

var_dump(@ftp_connect('totes.invalid', 0, 1));
var_dump(@ftp_connect('totes.invalid', 65535, 1));
?>
--EXPECT--
ValueError: ftp_connect(): Argument #2 ($port) must be between 0 and 65535
ValueError: ftp_connect(): Argument #2 ($port) must be between 0 and 65535
ValueError: ftp_connect(): Argument #2 ($port) must be between 0 and 65535
ValueError: ftp_connect(): Argument #2 ($port) must be between 0 and 65535
ValueError: ftp_connect(): Argument #2 ($port) must be between 0 and 65535
bool(false)
bool(false)
