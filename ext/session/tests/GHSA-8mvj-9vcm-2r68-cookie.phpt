--TEST--
GHSA-8mvj-9vcm-2r68 (Strict mode files handler stats paths outside save_path from a cookie)
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
session.save_handler=files
session.name=PHPSESSID
session.use_cookies=1
session.use_only_cookies=1
session.use_strict_mode=1
session.cache_limiter=
--COOKIE--
PHPSESSID=x/../../GHSA-8mvj-9vcm-2r68-cookie.php
--FILE--
<?php
$savePath = __DIR__ . '/GHSA-8mvj-9vcm-2r68-cookie';
mkdir($savePath . '/sess_x', 0777, true);
session_save_path($savePath);

var_dump(session_start(), session_id() === $_COOKIE['PHPSESSID']);
session_destroy();
?>
--CLEAN--
<?php
$savePath = __DIR__ . '/GHSA-8mvj-9vcm-2r68-cookie';
@rmdir($savePath . '/sess_x');
@rmdir($savePath);
?>
--EXPECT--
bool(true)
bool(false)
