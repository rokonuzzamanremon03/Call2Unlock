using System;
using System.IO;
using System.Linq;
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

            // সিগন্যাল ম্যাচিং প্যাটার্ন (SIP INVITE Header থেকে কলার আইডি বের করা)
            // উদাহরণ: From: "Caller" <sip:+8801712345678@sip.provider.com>
            Regex sipInviteRegex = new Regex(@"From:\s*(?:""[^""]*""\s*)?<sip:([^@>]+)@", RegexOptions.IgnoreCase);

            long lastFilePosition = 0;
            string currentLogFile = string.Empty;

            while (!stoppingToken.IsCancellationRequested)
            {
                try
                {
                    if (Directory.Exists(logDir))
                    {
                        var latestFile = new DirectoryInfo(logDir)
                            .GetFiles("*.log", SearchOption.AllDirectories)
                            .OrderByDescending(f => f.LastWriteTime)
                            .FirstOrDefault();

                        if (latestFile != null)
                        {
                            if (currentLogFile != latestFile.FullName)
                            {
                                currentLogFile = latestFile.FullName;
                                lastFilePosition = latestFile.Length; // শুধু নতুন লগ পড়বে
                            }

                            using var fs = new FileStream(currentLogFile, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
                            if (fs.Length > lastFilePosition)
                            {
                                fs.Seek(lastFilePosition, SeekOrigin.Begin);
                                using var reader = new StreamReader(fs);
                                string newContent = await reader.ReadToEndAsync();
                                lastFilePosition = fs.Position;

                                if (newContent.Contains("INVITE sip:", StringComparison.OrdinalIgnoreCase))
                                {
                                    var match = sipInviteRegex.Match(newContent);
                                    if (match.Success)
                                    {
                                        string incomingCaller = match.Groups[1].Value.Trim();
                                        if (IsAuthorizedCaller(incomingCaller, allowedNumber))
                                        {
                                            // ডাবল ট্রিগার প্রতিরোধ (৫ সেকেন্ড কুলডাউন)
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
                }
                catch
                {
                    // ফাইল লক থাকলে পরের সাইকেলে আবার চেষ্টা করবে
                }

                await Task.Delay(300, stoppingToken); // প্রতি 300ms পর পর চেক করবে (রিয়েল-টাইম)
            }
        }

        private bool IsAuthorizedCaller(string incoming, string allowed)
        {
            string cleanIncoming = Regex.Replace(incoming, @"[^\d+]", "");
            string cleanAllowed = Regex.Replace(allowed, @"[^\d+]", "");

            if (string.IsNullOrEmpty(cleanIncoming) || string.IsNullOrEmpty(cleanAllowed))
                return false;

            // কান্ট্রি কোড (+88) ছাড়া বা সহ ম্যাচিং
            return cleanIncoming.EndsWith(cleanAllowed.TrimStart('+')) || 
                   cleanAllowed.EndsWith(cleanIncoming.TrimStart('+'));
        }
    }
}