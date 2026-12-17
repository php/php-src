--TEST--
GH-26201 (Userspace stream_eof(), dir_readdir() and dir_rewinddir() closing their own stream)
--FILE--
<?php
class W {
    public $context;
    function stream_open($path, $mode, $options, &$opened_path) { return true; }
    function stream_read($count) { return ""; }
    function stream_eof() { global $s; var_dump(fclose($s)); return true; }
}

class D {
    public $context;
    function dir_opendir($path, $options) { return true; }
    function dir_readdir() { global $d; closedir($d); return "a"; }
    function dir_rewinddir() { global $d; closedir($d); return true; }
    function dir_closedir() { return true; }
}

stream_wrapper_register("gh26201", "W");
$s = fopen("gh26201://x", "r");
var_dump(feof($s));

stream_wrapper_register("gh26201dir", "D");
$d = opendir("gh26201dir://x");
var_dump(readdir($d));
rewinddir($d);
closedir($d);

/* readdir() without an argument uses the default directory; drop the last other reference from the handler */
class D2 {
    public $context;
    function dir_opendir($path, $options) { return true; }
    function dir_readdir() {
        global $d2, $other;
        if ($d2 !== null) { $d2 = null; $other = opendir(__DIR__); }
        return "b";
    }
    function dir_closedir() { return true; }
}
stream_wrapper_register("gh26201dir2", "D2");
$d2 = opendir("gh26201dir2://x");
var_dump(readdir());

/* The handler's return value can run user code as well: __toString() when it is converted, __destruct() when it is released */
class S {
    function __toString(): string { global $d3; closedir($d3); return "c"; }
}
class R {
    function __destruct() { global $d3; closedir($d3); }
}
class D3 {
    public $context;
    function dir_opendir($path, $options) { return true; }
    function dir_readdir() { return new S; }
    function dir_rewinddir() { return new R; }
    function dir_closedir() { return true; }
}
stream_wrapper_register("gh26201dir3", "D3");
$d3 = opendir("gh26201dir3://x");
var_dump(readdir($d3));
rewinddir($d3);
closedir($d3);

/* So can the error handler, for the warning about a missing dir_readdir() */
class D4 {
    public $context;
    function dir_opendir($path, $options) { return true; }
    function dir_closedir() { return true; }
}
stream_wrapper_register("gh26201dir4", "D4");
$d4 = opendir("gh26201dir4://x");
set_error_handler(function ($no, $msg) {
    global $d4;
    echo $msg, "\n";
    restore_error_handler();
    closedir($d4);
});
var_dump(readdir($d4));
closedir($d4);
echo "Done\n";
?>
--EXPECTF--
Warning: fclose(): %s in %s on line %d
bool(false)
bool(true)

Warning: closedir(): Cannot close the directory from within its own stream wrapper handler in %s on line %d
string(1) "a"

Warning: closedir(): Cannot close the directory from within its own stream wrapper handler in %s on line %d
string(1) "b"

Warning: closedir(): Cannot close the directory from within its own stream wrapper handler in %s on line %d
string(1) "c"

Warning: closedir(): Cannot close the directory from within its own stream wrapper handler in %s on line %d
readdir(): D4::dir_readdir is not implemented!

Warning: closedir(): Cannot close the directory from within its own stream wrapper handler in %s on line %d
bool(false)
Done
