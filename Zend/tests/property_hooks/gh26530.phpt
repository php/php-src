--TEST--
GH-26530 (#[\Deprecated] get hook is only reported on the first read)
--FILE--
<?php

class C {
    public $p {
        #[\Deprecated]
        get => 1;
    }
}

$c = new C;

echo "-- handler throws --\n";
set_error_handler(function (int $errno, string $message) {
    throw new Exception($message);
});
for ($i = 0; $i < 3; $i++) {
    try {
        var_dump($c->p);
    } catch (Exception $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}

echo "-- handler returns --\n";
set_error_handler(function (int $errno, string $message) {
    echo $message, "\n";
    return true;
});
for ($i = 0; $i < 3; $i++) {
    var_dump($c->p);
}

?>
--EXPECT--
-- handler throws --
Exception: Method C::$p::get() is deprecated
Exception: Method C::$p::get() is deprecated
Exception: Method C::$p::get() is deprecated
-- handler returns --
Method C::$p::get() is deprecated
int(1)
Method C::$p::get() is deprecated
int(1)
Method C::$p::get() is deprecated
int(1)
