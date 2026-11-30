--TEST--
GH-25920: Reentrant shutdown registration does not invalidate the table being destroyed
--EXTENSIONS--
session
--FILE--
<?php
class Late {
    public function __destruct() {
        echo "late callback released\n";
    }
}
class RegisterLate {
    public function __destruct() {
        register_shutdown_function('strlen', new Late);
    }
}
session_set_save_handler(new SessionHandler, true);
header_register_callback(function () {
    register_shutdown_function('strlen', new RegisterLate);
    for ($i = 0; $i < 29; $i++) {
        register_shutdown_function('strlen', 'x');
    }
});
?>
--EXPECT--
late callback released
