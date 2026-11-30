using System;
using System.IO;
using System.IO.Pipes;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using System.Threading.Tasks;

namespace Call2Unlock.Service
{
    public class PipeServer
    {
        private readonly string _pipeName;

        public PipeServer(string pipeName)
        {
            _pipeName = pipeName;
        }

        public async Task SendUnlockSignalAsync(string username, string password)
        {
            try
            {
                using var pipeClient = new NamedPipeClientStream(".", _pipeName, PipeDirection.Out);
                // 3 সেকেন্ড অপেক্ষা করবে LogonUI পাইপের সাথে কানেক্ট হওয়ার জন্য
                await pipeClient.ConnectAsync(3000);

                string payload = $"{username}|{password}";
                byte[] buffer = Encoding.Unicode.GetBytes(payload);

                await pipeClient.WriteAsync(buffer, 0, buffer.Length);
                await pipeClient.FlushAsync();
            }
            catch (TimeoutException)
            {
                // ল্যাপটপ বর্তমানে লক করা নেই বা লগইন স্ক্রিন অ্যাক্টিভ নেই
            }
            catch (Exception ex)
            {
                File.AppendAllText("C:\\ProgramData\\Call2Unlock_service.log", $"[{DateTime.Now}] Pipe Error: {ex.Message}\n");
            }
        }
    }
}