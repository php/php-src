--TEST--
array_sum() does not discard exit() called by an error handler
--FILE--
<?php

set_error_handler(function (int $errno, string $errstr) {
    echo "Error handler: $errstr\n";
    exit("Exit\n");
});

var_dump(array_sum([1, "5 apples"]));

echo "Not reached\n";

?>
--EXPECT--
Error handler: A non-numeric value encountered
Exit
