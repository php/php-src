--TEST--
php_strip_whitespace() does not discard exit()
--FILE--
<?php

ob_start(function (string $buffer) {
    static $exited = false;
    if (!$exited) {
        $exited = true;
        exit();
    }
    return $buffer;
}, 1);

file_put_contents(__DIR__ . '/php_strip_whitespace_exit_in_output_handler.inc', '<?php /* never closed');

var_dump(php_strip_whitespace(__DIR__ . '/php_strip_whitespace_exit_in_output_handler.inc'));

echo "\nNot reached\n";

?>
--CLEAN--
<?php

@unlink(__DIR__ . '/php_strip_whitespace_exit_in_output_handler.inc');

?>
--EXPECT--
string(6) "<?php "
