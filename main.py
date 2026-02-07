import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv('hll_data.csv')

plt.figure(figsize=(10, 5))
plt.plot(df['Step'], df['SingleRun_True'], 'k--', label='Истинное значение $F_0^t$')
plt.plot(df['Step'], df['SingleRun_Est'], 'b-', label='Оценка $N_t$ (один прогон)')
plt.title('График №1: Сравнение оценки и истинного значения')
plt.xlabel('Размер обработанной части потока')
plt.ylabel('Количество уникальных элементов')
plt.legend()
plt.grid(True)
plt.savefig('graph_1_accuracy.png')
plt.show()

plt.figure(figsize=(10, 5))
plt.plot(df['Step'], df['Est_Mean'], 'r-', label='Среднее значение оценки $\mathbb{E}(N_t)$')

plt.fill_between(df['Step'],
                 df['Est_Mean'] - df['Est_StdDev'],
                 df['Est_Mean'] + df['Est_StdDev'],
                 color='red', alpha=0.2, label='Область неопределенности ($\pm\sigma_{N_t}$)')

plt.title('График №2: Статистики и область неопределенности')
plt.xlabel('Размер обработанной части потока')
plt.ylabel('Количество уникальных элементов')
plt.legend()
plt.grid(True)
plt.savefig('graph_2_stats.png')
plt.show()