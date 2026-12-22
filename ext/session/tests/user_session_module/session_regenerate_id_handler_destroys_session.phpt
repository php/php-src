--TEST--
session_regenerate_id() when the save handler tries to destroy the session
--INI--
session.gc_probability=0
--EXTENSIONS--
session
--FILE--
<?php

ob_start();

class MySessionHandler extends SessionHandler
{
    public function destroy(string $id): bool
    {
        session_destroy();
        return true;
    }
}

session_set_save_handler(new MySessionHandler(), true);
session_start();

var_dump(session_regenerate_id(true));
var_dump(session_status() === PHP_SESSION_ACTIVE);

?>
--EXPECTF--
Warning: session_destroy(): Cannot call session save handler in a recursive manner in %s on line %d
bool(true)
bool(true)
