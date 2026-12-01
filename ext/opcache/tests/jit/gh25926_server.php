<?php
if (isset($_GET['jit'])) {
    var_dump(@ini_set('opcache.jit', $_GET['jit']));
} else {
    $jit = opcache_get_status(false)['jit'];
    var_dump(
        opcache_get_configuration()['directives']['opcache.jit'],
        $jit['enabled'],
        $jit['on'],
        $jit['kind'],
        $jit['opt_level'],
    );
}
