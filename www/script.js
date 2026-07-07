/**
 * LightHTTP - 示例JavaScript文件
 * 用于测试静态文件服务
 */
(function() {
    'use strict';

    // 页面加载完成后执行
    document.addEventListener('DOMContentLoaded', function() {
        console.log('LightHTTP Server - JavaScript loaded successfully!');
        console.log('Current time:', new Date().toLocaleString());
        console.log('User Agent:', navigator.userAgent);
    });

    // 简单的工具函数
    window.LightHTTP = {
        version: '1.0.0',
        getServerInfo: function() {
            return {
                server: 'LightHTTP',
                version: this.version,
                platform: 'GNU/Linux'
            };
        }
    };
})();
