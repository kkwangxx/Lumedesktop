export async function prepareInitialView(root) {
  const document = root.ownerDocument;
  const view = document.defaultView;
  const images = [...root.querySelectorAll("img")];
  await Promise.all([document.fonts.ready, ...images.map(image => image.decode())]);
  await new Promise(resolve => view.requestAnimationFrame(resolve));
  await new Promise(resolve => view.requestAnimationFrame(resolve));
}
