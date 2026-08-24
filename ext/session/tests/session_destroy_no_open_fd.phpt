--TEST--
Session files: destroy removes session file even without an open descriptor
--EXTENSIONS--
session
--INI--
session.use_strict_mode=0
session.use_cookies=0
session.cache_limiter=
session.save_handler=files
--FILE--
<?php

// Skipping the parent read() leaves the files module without a descriptor.
class NoReadHandler extends SessionHandler {
    public function read(string $id): string|false {
        return '';
    }
}

$dir = __DIR__ . '/session_destroy_no_open_fd';
$sid = 'abcdefghijklmnopqrstuvwx01234567';
$file = $dir . '/sess_' . $sid;

@mkdir($dir);
touch($file);

session_save_path($dir);
session_set_save_handler(new NoReadHandler());
session_id($sid);

var_dump(session_start());
var_dump(session_destroy());
var_dump(file_exists($file));
?>
--CLEAN--
<?php
$dir = __DIR__ . '/session_destroy_no_open_fd';
@unlink($dir . '/sess_abcdefghijklmnopqrstuvwx01234567');
@rmdir($dir);
?>
--EXPECT--
bool(true)
bool(true)
bool(false)
