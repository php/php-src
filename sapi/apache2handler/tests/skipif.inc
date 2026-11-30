<?php
// Do not run on Windows
if (substr(PHP_OS, 0, 3) == 'WIN') {
    die("skip not for Windows");
}
// The server does not serve requests as root without switching to another user
if (exec('whoami') === 'root') {
    die('skip Refusing to run as root');
}

require_once "tester.inc";

Apache2Handler\Tester::skipIfNotSupported();
