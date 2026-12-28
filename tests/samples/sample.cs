using System;

namespace Sample
{
    /// <summary>Documentation</summary>
    public record Point(int X, int Y);

    internal static class Program
    {
        private static async Task Main(string[] args)
        {
            string path = @"C:\Temp\file.txt";
            Console.WriteLine($"{path}: {args.Length}");
            #region Work
            await Task.Delay(100); // wait
            #endregion
        }
    }
}
