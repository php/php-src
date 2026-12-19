--TEST--
CGI: user.ini scan stays within doc_root boundaries
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php

include "include.inc";

$php = get_cgi_path();
reset_env_vars();
putenv("REDIRECT_STATUS=1");
putenv("REQUEST_METHOD=GET");
putenv("QUERY_STRING=");

$workDir = __DIR__ . '/user-ini-boundary';
foreach (['site', 'site-evil/app', 'empty/app', 'inside/app'] as $dir) {
    @mkdir($workDir . '/' . $dir, 0777, true);
}
foreach (['site-evil/app', 'empty/app', 'inside/app'] as $dir) {
    file_put_contents($workDir . '/' . $dir . '/info.php', "<?php echo ini_get('memory_limit');");
}
file_put_contents($workDir . '/site-evil/.user.ini', "memory_limit=66M\n");
file_put_contents($workDir . '/empty/.user.ini', "memory_limit=55M\n");
file_put_contents($workDir . '/inside/.user.ini', "memory_limit=44M\n");

function run_cgi(string $php, string $file, string $docRoot): string
{
    putenv("SCRIPT_FILENAME=" . $file);
    putenv("PATH_TRANSLATED=" . $file);
    putenv("DOCUMENT_ROOT=" . $docRoot);
    $output = shell_exec("$php -n -d user_ini.cache_ttl=0 $file");
    $parts = preg_split("/\r?\n\r?\n/", $output, 2);
    return trim($parts[1] ?? $output);
}

echo 'sibling: ', run_cgi($php, $workDir . '/site-evil/app/info.php', $workDir . '/site'), "\n";
echo 'empty: ', run_cgi($php, $workDir . '/empty/app/info.php', ''), "\n";
echo 'inside: ', run_cgi($php, $workDir . '/inside/app/info.php', $workDir . '/inside'), "\n";

echo "Done\n";
?>
--EXPECT--
sibling: 128M
empty: 128M
inside: 44M
Done
--CLEAN--
<?php
$workDir = __DIR__ . '/user-ini-boundary';
foreach (['site-evil/app/info.php', 'empty/app/info.php', 'inside/app/info.php',
        'site-evil/.user.ini', 'empty/.user.ini', 'inside/.user.ini'] as $file) {
    @unlink($workDir . '/' . $file);
}
foreach (['site-evil/app', 'empty/app', 'inside/app', 'site', 'site-evil', 'empty', 'inside', ''] as $dir) {
    @rmdir($workDir . '/' . $dir);
}
?>
