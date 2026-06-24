import os
import json
import pandas as pd
import numpy as np

def generate_dashboard(csv_path="data/processed/backtest_results.csv", output_html="research/dashboard.html"):
    if not os.path.exists(csv_path):
        print(f"Backtest results CSV {csv_path} not found. Run the C++ backtester first.")
        return
        
    print(f"Reading backtest results from {csv_path}...")
    df = pd.read_csv(csv_path)
    
    # Calculate performance metrics
    initial_equity = df["equity"].iloc[0]
    final_equity = df["equity"].iloc[-1]
    total_return = (final_equity - initial_equity) / initial_equity * 100.0
    
    # Drawdown
    equity_curve = df["equity"].values
    peaks = np.maximum.accumulate(equity_curve)
    drawdowns = (peaks - equity_curve) / peaks * 100.0
    max_dd = np.max(drawdowns)
    
    # Trades detection
    df["position_change"] = df["position"].diff().fillna(0)
    trades = df[df["position_change"] != 0]
    total_trades = len(trades)
    
    # Latencies (convert to microseconds for readability in charts)
    latencies_us = df["latency_ns"].values / 1000.0
    inf_latencies_us = df["inference_latency_ns"].values / 1000.0
    
    mean_lat = np.mean(latencies_us)
    p50_lat = np.percentile(latencies_us, 50)
    p90_lat = np.percentile(latencies_us, 90)
    p99_lat = np.percentile(latencies_us, 99)
    
    mean_inf = np.mean(inf_latencies_us)
    p50_inf = np.percentile(inf_latencies_us, 50)
    p99_inf = np.percentile(inf_latencies_us, 99)

    # Format data for embedding into HTML
    timestamps = (df["timestamp"].values - df["timestamp"].iloc[0]) / 1e9 # relative seconds
    
    chart_data = {
        "seconds": timestamps.tolist(),
        "equity": df["equity"].tolist(),
        "drawdowns": drawdowns.tolist(),
        "mid_price": df["mid_price"].tolist(),
        "position": df["position"].tolist(),
        "latency_us": latencies_us.tolist(),
        "inf_latency_us": inf_latencies_us.tolist()
    }
    
    # Create HTML report
    html_content = f"""<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Hybrid C++/LibTorch Backtester Dashboard</title>
    <!-- Plotly.js CDN -->
    <script src="https://cdn.plot.ly/plotly-2.24.1.min.js"></script>
    <style>
        :root {{
            --bg-color: #f8fafc;
            --card-bg: #ffffff;
            --text-color: #0f172a;
            --text-muted: #64748b;
            --border-color: #e2e8f0;
            --primary: #6366f1;
            --primary-gradient: linear-gradient(135deg, #4f46e5, #6366f1);
            --success: #10b981;
            --danger: #ef4444;
            --card-shadow: 0 4px 6px -1px rgb(0 0 0 / 0.1), 0 2px 4px -2px rgb(0 0 0 / 0.1);
        }}

        body.dark-mode {{
            --bg-color: #0f172a;
            --card-bg: #1e293b;
            --text-color: #f1f5f9;
            --text-muted: #94a3b8;
            --border-color: #334155;
            --card-shadow: 0 4px 6px -1px rgb(0 0 0 / 0.3), 0 2px 4px -2px rgb(0 0 0 / 0.3);
        }}

        * {{
            margin: 0;
            padding: 0;
            box-sizing: border-box;
            font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
            transition: background-color 0.3s, border-color 0.3s, color 0.3s;
        }}

        body {{
            background-color: var(--bg-color);
            color: var(--text-color);
            padding: 2rem;
            min-height: 100vh;
        }}

        header {{
            display: flex;
            justify-content: space-between;
            align-items: center;
            margin-bottom: 2rem;
            border-bottom: 1px solid var(--border-color);
            padding-bottom: 1rem;
        }}

        .title-area h1 {{
            font-size: 1.8rem;
            font-weight: 700;
            background: var(--primary-gradient);
            -webkit-background-clip: text;
            -webkit-text-fill-color: transparent;
        }}

        .title-area p {{
            color: var(--text-muted);
            margin-top: 0.25rem;
            font-size: 0.9rem;
        }}

        .theme-toggle {{
            background: none;
            border: 1px solid var(--border-color);
            padding: 0.5rem 1rem;
            border-radius: 0.5rem;
            cursor: pointer;
            color: var(--text-color);
            font-weight: 600;
            display: flex;
            align-items: center;
            gap: 0.5rem;
            box-shadow: var(--card-shadow);
        }}

        .theme-toggle:hover {{
            background-color: var(--border-color);
        }}

        .metrics-grid {{
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
            gap: 1.5rem;
            margin-bottom: 2rem;
        }}

        .metric-card {{
            background-color: var(--card-bg);
            border: 1px solid var(--border-color);
            border-radius: 0.75rem;
            padding: 1.5rem;
            box-shadow: var(--card-shadow);
        }}

        .metric-label {{
            font-size: 0.85rem;
            color: var(--text-muted);
            font-weight: 600;
            text-transform: uppercase;
            letter-spacing: 0.05em;
        }}

        .metric-value {{
            font-size: 1.75rem;
            font-weight: 700;
            margin-top: 0.5rem;
        }}

        .metric-value.positive {{
            color: var(--success);
        }}

        .metric-value.negative {{
            color: var(--danger);
        }}

        .charts-container {{
            display: flex;
            flex-direction: column;
            gap: 2rem;
        }}

        .chart-card {{
            background-color: var(--card-bg);
            border: 1px solid var(--border-color);
            border-radius: 0.75rem;
            padding: 1.5rem;
            box-shadow: var(--card-shadow);
        }}

        .chart-title {{
            font-size: 1.1rem;
            font-weight: 600;
            margin-bottom: 1rem;
            color: var(--text-color);
        }}

        .plotly-chart {{
            width: 100%;
            height: 400px;
        }}

        .latency-row {{
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 1.5rem;
        }}

        @media (max-width: 768px) {{
            .latency-row {{
                grid-template-columns: 1fr;
            }}
            body {{
                padding: 1rem;
            }}
        }}
    </style>
</head>
<body>
    <header>
        <div class="title-area">
            <h1>Hybrid C++/LibTorch Backtester Dashboard</h1>
            <p>High-frequency trade simulation & execution analysis</p>
        </div>
        <button class="theme-toggle" id="theme-btn">
            <span id="theme-icon">🌙</span> <span id="theme-text">Dark Mode</span>
        </button>
    </header>

    <main>
        <div class="metrics-grid">
            <div class="metric-card">
                <div class="metric-label">Total Return</div>
                <div class="metric-value {"positive" if total_return >= 0 else "negative"}">{total_return:+.3f}%</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">Max Drawdown</div>
                <div class="metric-value negative">{max_dd:.3f}%</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">Executed Trades</div>
                <div class="metric-value">{total_trades}</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">Median Loop Latency</div>
                <div class="metric-value" style="color: var(--primary);">{p50_lat:.2f} μs</div>
            </div>
            <div class="metric-card">
                <div class="metric-label">p99 Loop Latency</div>
                <div class="metric-value" style="color: var(--primary);">{p99_lat:.2f} μs</div>
            </div>
        </div>

        <div class="charts-container">
            <div class="chart-card">
                <div class="chart-title">Equity Curve & Portfolio Drawdown</div>
                <div id="equity-chart" class="plotly-chart"></div>
            </div>

            <div class="chart-card">
                <div class="chart-title">Market Mid-Price & Strategy Position</div>
                <div id="price-pos-chart" class="plotly-chart"></div>
            </div>

            <div class="latency-row">
                <div class="chart-card">
                    <div class="chart-title">Execution Latency Distribution</div>
                    <div id="latency-dist-chart" class="plotly-chart"></div>
                </div>
                <div class="chart-card">
                    <div class="chart-title">ML Inference Overhead vs Core Loop</div>
                    <div id="inference-chart" class="plotly-chart"></div>
                </div>
            </div>
        </div>
    </main>

    <script>
        const data = {json.dumps(chart_data)};
        
        // Setup state
        let isDarkMode = false;
        
        function getPlotlyColors() {{
            return isDarkMode ? {{
                plot_bgcolor: '#1e293b',
                paper_bgcolor: '#1e293b',
                font_color: '#f1f5f9',
                grid_color: '#334155',
                line_color: '#38bdf8'
            }} : {{
                plot_bgcolor: '#ffffff',
                paper_bgcolor: '#ffffff',
                font_color: '#0f172a',
                grid_color: '#e2e8f0',
                line_color: '#0284c7'
            }};
        }}

        function drawCharts() {{
            const colors = getPlotlyColors();
            
            // 1. Equity Curve
            const traceEquity = {{
                x: data.seconds,
                y: data.equity,
                type: 'scatter',
                mode: 'lines',
                name: 'Portfolio Equity',
                line: {{ color: '#6366f1', width: 2 }}
            }};
            
            const traceDrawdown = {{
                x: data.seconds,
                y: data.drawdowns,
                type: 'scatter',
                mode: 'lines',
                name: 'Drawdown %',
                yaxis: 'y2',
                fill: 'tozeroy',
                line: {{ color: '#ef4444', width: 1 }},
                fillcolor: 'rgba(239, 68, 68, 0.15)'
            }};
            
            const equityLayout = {{
                plot_bgcolor: colors.plot_bgcolor,
                paper_bgcolor: colors.paper_bgcolor,
                font: {{ color: colors.font_color }},
                margin: {{ t: 20, b: 40, l: 60, r: 60 }},
                xaxis: {{ 
                    title: 'Time Elapsed (Seconds)', 
                    gridcolor: colors.grid_color,
                    zerolinecolor: colors.grid_color
                }},
                yaxis: {{ 
                    title: 'Equity ($)', 
                    gridcolor: colors.grid_color,
                    zerolinecolor: colors.grid_color
                }},
                yaxis2: {{
                    title: 'Drawdown %',
                    overlaying: 'y',
                    side: 'right',
                    range: [100, 0],
                    showgrid: false
                }},
                legend: {{ orientation: 'h', y: 1.15 }}
            }};
            
            Plotly.newPlot('equity-chart', [traceEquity, traceDrawdown], equityLayout);

            // 2. Mid Price & Position
            const tracePrice = {{
                x: data.seconds,
                y: data.mid_price,
                type: 'scatter',
                mode: 'lines',
                name: 'Mid Price',
                line: {{ color: colors.line_color, width: 2 }}
            }};
            
            const tracePos = {{
                x: data.seconds,
                y: data.position,
                type: 'scatter',
                mode: 'lines',
                name: 'Position Qty',
                yaxis: 'y2',
                line: {{ color: '#10b981', width: 1.5, shape: 'hv' }}
            }};
            
            const pricePosLayout = {{
                plot_bgcolor: colors.plot_bgcolor,
                paper_bgcolor: colors.paper_bgcolor,
                font: {{ color: colors.font_color }},
                margin: {{ t: 20, b: 40, l: 60, r: 60 }},
                xaxis: {{ 
                    title: 'Time Elapsed (Seconds)', 
                    gridcolor: colors.grid_color,
                    zerolinecolor: colors.grid_color
                }},
                yaxis: {{ 
                    title: 'Asset Mid Price', 
                    gridcolor: colors.grid_color,
                    zerolinecolor: colors.grid_color
                }},
                yaxis2: {{
                    title: 'Position (Units)',
                    overlaying: 'y',
                    side: 'right',
                    showgrid: false
                }},
                legend: {{ orientation: 'h', y: 1.15 }}
            }};
            
            Plotly.newPlot('price-pos-chart', [tracePrice, tracePos], pricePosLayout);

            // 3. Latency Histogram
            const traceLatDist = {{
                x: data.latency_us,
                type: 'histogram',
                name: 'Total Loop',
                xbins: {{ size: 0.1 }},
                marker: {{ color: 'rgba(99, 102, 241, 0.7)' }}
            }};
            
            const latDistLayout = {{
                plot_bgcolor: colors.plot_bgcolor,
                paper_bgcolor: colors.paper_bgcolor,
                font: {{ color: colors.font_color }},
                margin: {{ t: 20, b: 40, l: 60, r: 20 }},
                xaxis: {{ 
                    title: 'Latency (Microseconds)', 
                    gridcolor: colors.grid_color, 
                    range: [0, {p90_lat * 1.5}],
                    zerolinecolor: colors.grid_color
                }},
                yaxis: {{ 
                    title: 'Tick Count', 
                    gridcolor: colors.grid_color,
                    zerolinecolor: colors.grid_color
                }}
            }};
            
            Plotly.newPlot('latency-dist-chart', [traceLatDist], latDistLayout);

            // 4. ML Inference vs Loop Boxplot
            const traceBoxLoop = {{
                y: data.latency_us,
                type: 'box',
                name: 'Total Loop',
                marker: {{ color: '#6366f1' }}
            }};
            
            const traceBoxInf = {{
                y: data.inf_latency_us,
                type: 'box',
                name: 'ML Inference',
                marker: {{ color: '#10b981' }}
            }};
            
            const inferenceLayout = {{
                plot_bgcolor: colors.plot_bgcolor,
                paper_bgcolor: colors.paper_bgcolor,
                font: {{ color: colors.font_color }},
                margin: {{ t: 20, b: 40, l: 60, r: 20 }},
                yaxis: {{ 
                    title: 'Latency (Microseconds)', 
                    gridcolor: colors.grid_color,
                    range: [0, {p99_lat * 1.2}],
                    zerolinecolor: colors.grid_color
                }}
            }};
            
            Plotly.newPlot('inference-chart', [traceBoxLoop, traceBoxInf], inferenceLayout);
        }}

        // Theme Toggle Logic
        const themeBtn = document.getElementById('theme-btn');
        const themeIcon = document.getElementById('theme-icon');
        const themeText = document.getElementById('theme-text');
        
        themeBtn.addEventListener('click', () => {{
            isDarkMode = !isDarkMode;
            if (isDarkMode) {{
                document.body.classList.add('dark-mode');
                themeIcon.textContent = '☀️';
                themeText.textContent = 'Light Mode';
            }} else {{
                document.body.classList.remove('dark-mode');
                themeIcon.textContent = '🌙';
                themeText.textContent = 'Dark Mode';
            }}
            drawCharts();
        }});
        
        // Initial Draw
        drawCharts();
    </script>
</body>
</html>
"""
    
    with open(output_html, "w", encoding="utf-8") as f:
        f.write(html_content)
    print(f"Interactive performance dashboard successfully saved to {output_html}")

if __name__ == "__main__":
    generate_dashboard()
