--TEST--
Fatal error during compilation replaces the exception thrown by an error handler
--FILE--
<?php

set_error_handler(function ($errno, $errstr) {
    echo "Handler: $errstr\n";
    throw new Exception('pending exception');
});

register_shutdown_function(function () {
    echo "Shutdown\n";
});

try {
    /* The first function emits a deprecation during compilation, and the error
     * handler throws. Compilation goes on with the exception pending, until
     * the second function triggers a fatal error that unwinds the stack. */
    eval('function f($a = null, $b) {} function g(?mixed $a) {}');
} catch (Exception $e) {
    echo "Not reached (catch): ", $e->getMessage(), "\n";
}

echo "Not reached (main)\n";

?>
--EXPECTF--
Handler: f(): Optional parameter $a declared before required parameter $b is implicitly treated as a required parameter

Fatal error: Type mixed cannot be marked as nullable since mixed already includes null in %s on line %d
Shutdown
