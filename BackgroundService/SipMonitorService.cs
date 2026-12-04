using System;
using System.IO;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Configuration;

namespace Call2Unlock.Service
{
    public class SipMonitorService : BackgroundService
    {
        private readonly IConfiguration _config;
        private readonly PipeServer _pipeServer;
        private DateTime _lastUnlockTime = DateTime.MinValue;

        public SipMonitorService(IConfiguration config)
        {
            _config = config;
            string pipeName = _config["Call2UnlockSettings:PipeName"] ?? "Call2UnlockPipe";
            _pipeServer = new PipeServer(pipeName);
        }

        protected override async Task ExecuteAsync(CancellationToken stoppingToken)
        {
            string logDir = _config["Call2UnlockSettings:PortSipLogDirectory"] ?? "";
            string allowedNumber = _config["Call2UnlockSettings:AllowedCallerNumber"] ?? "";
            string username = _config["Call2UnlockSettings:TargetUsername"] ?? "";
            string password = _config["Call2UnlockSettings:TargetPassword"] ?? "";

            Regex sipInviteRegex = new Regex(
                @"(?:From:\s*(?:""[^""]*""\s*)?<sip:([^@>;]+)@|INVITE\s+sip:([^@>;]+)@)",
                RegexOptions.IgnoreCase);

            long lastFilePosition = 0;
            string currentLogFile = string.Empty;

            while (!stoppingToken.IsCancellationRequested)
            {
                try
                {
                    string logFilePath = Path.Combine(logDir, "MicroSIP_log.txt");

                    if (File.Exists(logFilePath))
                    {
                        var fileInfo = new FileInfo(logFilePath);
                        if (currentLogFile != fileInfo.FullName)
                        {
                            currentLogFile = fileInfo.FullName;
                            lastFilePosition = fileInfo.Length;
                        }

                        using var fs = new FileStream(fileInfo.FullName, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
                        if (fs.Length < lastFilePosition)
                        {
                            lastFilePosition = 0;
                        }

                        if (fs.Length > lastFilePosition)
                        {
                            fs.Seek(lastFilePosition, SeekOrigin.Begin);
                            using var reader = new StreamReader(fs);
                            string newContent = await reader.ReadToEndAsync();
                            lastFilePosition = fs.Position;

                            if (newContent.Contains("INVITE", StringComparison.OrdinalIgnoreCase))
                            {
                                var match = sipInviteRegex.Match(newContent);
                                if (match.Success)
                                {
                                    string incomingCaller = match.Groups[1].Success
                                        ? match.Groups[1].Value.Trim()
                                        : match.Groups[2].Value.Trim();

                                    if (IsAuthorizedCaller(incomingCaller, allowedNumber))
                                    {
                                        if ((DateTime.Now - _lastUnlockTime).TotalSeconds > 5)
                                        {
                                            _lastUnlockTime = DateTime.Now;
                                            await _pipeServer.SendUnlockSignalAsync(username, password);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                catch
                {
                    // Retry on next poll if file is locked
                }

                await Task.Delay(300, stoppingToken);
            }
        }

        private bool IsAuthorizedCaller(string incoming, string allowed)
        {
            string cleanIncoming = Regex.Replace(incoming, @"[^\d+]", "");
            string cleanAllowed = Regex.Replace(allowed, @"[^\d+]", "");

            if (string.IsNullOrEmpty(cleanIncoming) || string.IsNullOrEmpty(cleanAllowed))
                return false;

            return cleanIncoming.EndsWith(cleanAllowed.TrimStart('+')) ||
                   cleanAllowed.EndsWith(cleanIncoming.TrimStart('+'));
        }
    }
}