--TEST--
Apache: body errors after a response starts must not start another response
--SKIPIF--
<?php include "skipif.inc"; ?>
--FILE--
<?php
require_once "tester.inc";
$cfg = <<<'EOT'
php_admin_flag enable_post_data_reading Off
LimitRequestBody 16
ErrorDocument 400 /error.php
ErrorDocument 413 /error.php
EOT;
$code = [
    'index.php' => <<<'EOT'
    <?php
    ignore_user_abort(true);
    http_response_code((int) $_GET['status']);
    flush();
    file_get_contents('php://input');
    echo 'late-output';
    EOT,
    'error.php' => '<?php file_put_contents(__DIR__ . "/error-ran", "yes"); echo "error";',
];
$tester = new Apache2Handler\Tester($cfg, $code);
$tester->start();
$tester->expectLogStartNotices();
foreach ([200, 204, 304] as $status) {
    foreach (["Transfer-Encoding: chunked\r\n\r\nZZZZ\r\n", "Content-Length: 17\r\n\r\n" . str_repeat('x', 17)] as $body) {
        $responses = $tester->rawRequest("POST /index.php?status=$status HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n" . $body, 1);
        $responses[0]->expectStatus($status)->expectEmptyBody();
    }
}
$responses = $tester->rawRequest("HEAD /index.php?status=200 HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\nTransfer-Encoding: chunked\r\n\r\nZZZZ\r\n", 1, noBody: true);
$responses[0]->expectStatus(200)->expectEmptyBody();
if (file_exists($tester->getDocRoot() . '/error-ran')) {
    $tester->error('ErrorDocument ran after the response started');
}
$tester->terminate();
$tester->expectLogTerminatingNotices();
$tester->close();
?>
Done
--EXPECT--
Done
--CLEAN--
<?php require_once "tester.inc"; Apache2Handler\Tester::clean(); ?>
