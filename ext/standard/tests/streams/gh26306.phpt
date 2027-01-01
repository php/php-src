--TEST--
GH-26306 (stream_select() bypasses typed reference checks and crashes when a user wrapper modifies the arrays)
--SKIPIF--
<?php
if (substr(PHP_OS, 0, 3) == 'WIN') die('skip not for Windows');
?>
--FILE--
<?php
class TypedIntBox {
    public int $slot = 0;
}

class SelectMutatingWrapper {
    public $context;
    public static $castStream;
    public static $onCast;
    public static $onClose;

    public function stream_open(string $path, string $mode, int $options, ?string &$openedPath): bool {
        return true;
    }

    public function stream_cast(int $castAs) {
        if (self::$onCast !== null) {
            $fn = self::$onCast;
            self::$onCast = null;
            $fn();
        }
        return self::$castStream ?? false;
    }

    public function stream_close(): void {
        if (self::$onClose !== null) {
            $fn = self::$onClose;
            self::$onClose = null;
            $fn();
        }
    }
}

stream_wrapper_register('selmut', SelectMutatingWrapper::class);
[$idleA, $idleB] = stream_socket_pair(STREAM_PF_UNIX, STREAM_SOCK_STREAM, 0);
SelectMutatingWrapper::$castStream = $idleA;

echo "Overwriting \$read with a scalar during the cast:\n";
$r = [fopen('selmut://a', 'rb')];
$w = null;
$e = null;
SelectMutatingWrapper::$onCast = function () use (&$r) { $r = 99; };
var_dump(stream_select($r, $w, $e, 0));
var_dump($r);

echo "Binding \$read to a typed property during the cast:\n";
$box = new TypedIntBox();
$r = [fopen('selmut://b', 'rb')];
SelectMutatingWrapper::$onCast = function () use (&$r, $box) { $r = 1; $box->slot = &$r; };
try {
    stream_select($r, $w, $e, 0);
} catch (TypeError $ex) {
    echo $ex->getMessage(), "\n";
}
var_dump($box->slot);

echo "Binding \$write to a typed property, buffered read path:\n";
[$a, $b] = stream_socket_pair(STREAM_PF_UNIX, STREAM_SOCK_STREAM, 0);
fwrite($b, 'xy');
fread($a, 1);
$box = new TypedIntBox();
$r = [$a];
$w = [fopen('selmut://c', 'rb')];
SelectMutatingWrapper::$onCast = function () use (&$w, $box) { $w = 2; $box->slot = &$w; };
try {
    stream_select($r, $w, $e, 0);
} catch (TypeError $ex) {
    echo $ex->getMessage(), "\n";
}
var_dump($box->slot, count($r));

echo "Binding \$read to a typed property while the old array is released:\n";
$box = new TypedIntBox();
$r = [fopen('selmut://d', 'rb')];
$w = null;
SelectMutatingWrapper::$onCast = function () use (&$r) { $r = [fopen('selmut://close_hook', 'rb')]; };
SelectMutatingWrapper::$onClose = function () use (&$r, $box) { $r = 42; $box->slot = &$r; };
var_dump(stream_select($r, $w, $e, 0));
var_dump($box->slot);
?>
--EXPECT--
Overwriting $read with a scalar during the cast:
int(0)
array(0) {
}
Binding $read to a typed property during the cast:
Cannot assign array to reference held by property TypedIntBox::$slot of type int
int(1)
Binding $write to a typed property, buffered read path:
Cannot assign array to reference held by property TypedIntBox::$slot of type int
int(2)
int(1)
Binding $read to a typed property while the old array is released:
int(0)
int(42)
