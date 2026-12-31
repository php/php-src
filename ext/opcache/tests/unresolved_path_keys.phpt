--TEST--
Keys for unresolved paths do not use up the room for scripts
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.max_accelerated_files=223
opcache.revalidate_path=0
opcache.file_update_protection=0
opcache.file_cache=
opcache.file_cache_only=0
opcache.preload=
--FILE--
<?php
$dir = __DIR__ . '/unresolved_path_keys';
@mkdir($dir . '/sub', 0777, true);
for ($i = 0; $i < 230; $i++) {
    file_put_contents("$dir/f$i.php", "<?php return $i;");
}

function run(string $prefix, int $from, int $to): void {
    global $dir;
    for ($i = $from; $i < $to; $i++) {
        if ($i !== include "$dir/$prefix/f$i.php") {
            echo "wrong file included for $i\n";
        }
    }
    $status = opcache_get_status(false);
    $stats = $status['opcache_statistics'];
    // the test itself is a script too
    printf("scripts: %d, keys: %d/%d, unresolved: %d/%d, full: %s\n",
        $stats['num_cached_scripts'],
        $stats['num_cached_keys'], $stats['max_cached_keys'],
        $stats['num_unresolved_path_keys'], $stats['max_unresolved_path_keys'],
        json_encode($status['cache_full']));
}

run('sub/..', 0, 150);
echo "Unresolved keys are full\n";
run('sub/../.', 0, 150);
run('sub/.././.', 0, 150);
echo "Scripts can still be cached\n";
run('sub/..', 150, 200);
var_dump(opcache_is_script_cached("$dir/f199.php"));
echo "Scripts are full\n";
run('sub/..', 200, 230);
?>
--CLEAN--
<?php
$dir = __DIR__ . '/unresolved_path_keys';
array_map('unlink', glob("$dir/*.php"));
@rmdir("$dir/sub");
@rmdir($dir);
?>
--EXPECT--
scripts: 151, keys: 151/223, unresolved: 150/223, full: false
Unresolved keys are full
scripts: 151, keys: 151/223, unresolved: 223/223, full: false
scripts: 151, keys: 151/223, unresolved: 223/223, full: false
Scripts can still be cached
scripts: 201, keys: 201/223, unresolved: 223/223, full: false
bool(true)
Scripts are full
scripts: 223, keys: 223/223, unresolved: 223/223, full: true
